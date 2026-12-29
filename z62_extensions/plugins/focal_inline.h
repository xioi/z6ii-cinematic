/* SPDX-License-Identifier: MIT
 * JKWTCN, z7ii-extensions v0.45.0, sdk/core/inline_call.{c,h}.
 * Z6II C1.70 only. Keep the original mapping and synchronization checks.
 * This private copy excludes the unrelated property reader and public entry APIs.
 * See ../host/LICENSE.z7ii-extensions.
 */
/* Four Thumb instruction bytes and an eight-byte caller-owned branch island in the
 * C 1.70 main engine's relocated code. The next four bytes are checked too. */
struct z72_inline_site {
    u32 site, original, continuation, island;
};

enum z72_inline_result { Z72_INLINE_BUSY, Z72_INLINE_READY, Z72_INLINE_MISMATCH };


#ifdef FOCAL_HOST_TEST
static enum z72_inline_result z72_inline_call_install(const struct z72_inline_site *site,u32 target);
#else
#define FCL_HALF(a) (*(volatile unsigned short *)(a))
enum { EXEC_BASE=0x10000000u, WRITE_BASE=0xcc200000u, CODE_BYTES=0x900000u,
       TABLE=0xc2b54000u, LOAD_PC=0xf000f8dfu, SPIN_LIMIT=600000u };
enum { WAITING=1, PARKED, RELEASE, FINISHED };
static u32 fcl_busy,fcl_sequence,fcl_state;
static u32 fcl_core_id(void)
{
    u32 value;
    __asm__ volatile("mrc p15,0,%0,c0,c0,5" : "=r"(value));
    return value&255u;
}

static u32 fcl_mask_interrupts(void)
{
    u32 saved;
    __asm__ volatile("mrs %0,cpsr\n cpsid if\n isb sy" : "=r"(saved) :: "memory");
    return saved;
}

static void fcl_restore_interrupts(u32 saved)
{
    __asm__ volatile("msr cpsr_c,%0\n isb sy" :: "r"(saved) : "memory");
}

static int fcl_code_table(void)
{
    u32 ttbr,ttbcr,sctlr,dacr;
    __asm__ volatile("mrc p15,0,%0,c2,c0,0\n mrc p15,0,%1,c2,c0,2\n"
                     "mrc p15,0,%2,c1,c0,0\n mrc p15,0,%3,c3,c0,0"
                     : "=r"(ttbr),"=r"(ttbcr),"=r"(sctlr),"=r"(dacr));
    return !ttbcr && (ttbr&~0x3fffu)==TABLE && (sctlr&1u) && (dacr&12u)==4u;
}

static u32 fcl_alias(u32 address) { return WRITE_BASE+address-EXEC_BASE; }

static int fcl_mapped(u32 address)
{
    if (address<EXEC_BASE || address>=EXEC_BASE+CODE_BYTES) return 0;
    const volatile u32 *table=(const volatile u32 *)TABLE;
    u32 physical=fcl_alias(address)&~0xfffffu;
    return table[address>>20]==(physical|0xc426u) &&
           table[physical>>20]==(physical|0x14426u);
}

static void fcl_sync_fetch(void)
{
    u32 zero=0;
    __asm__ volatile("dsb sy\n mcr p15,0,%0,c7,c5,0\n mcr p15,0,%0,c7,c5,6\n dsb sy\n isb sy"
                     :: "r"(zero) : "memory");
}

static void fcl_publish(u32 address,u32 bytes)
{
    /* A halfword-aligned Thumb-2 entry can straddle two cache lines. */
    for (u32 line=address&~31u;line<address+bytes;line+=32u)
        __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(line) : "memory");
    fcl_sync_fetch();
}

static int fcl_change(u32 previous,u32 next)
{
    return __atomic_compare_exchange_n(&fcl_state,&previous,next,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}

static void fcl_park_peer(void *argument)
{
    u32 saved=fcl_mask_interrupts(),token=(u32)argument;
    if (fcl_code_table() && fcl_change(token|WAITING,token|PARKED)) {
        while (__atomic_load_n(&fcl_state,__ATOMIC_ACQUIRE)==(token|PARKED)) {}
        fcl_sync_fetch();
        __atomic_store_n(&fcl_state,token|FINISHED,__ATOMIC_RELEASE);
    }
    fcl_restore_interrupts(saved);
}

static int fcl_park(u32 token)
{
    u32 core=fcl_core_id();
    if (core>=2 || ((u32 (*)(void))0x1011ff88u)()!=(1u<<(core^1u))) return 0;
    __atomic_store_n(&fcl_state,token|WAITING,__ATOMIC_RELEASE);
    /* The native sender waits for acceptance. The callback remains parked
     * until the writer completes publication or rolls back. */
    ((void (*)(void (*)(void *),void *,u32,u32))0x1011fec0u)(fcl_park_peer,(void *)token,0,0);
    for (u32 i=0;i<SPIN_LIMIT;++i)
        if (__atomic_load_n(&fcl_state,__ATOMIC_ACQUIRE)==(token|PARKED)) return 1;
    return !fcl_change(token|WAITING,0);
}

static u32 fcl_branch(u32 site,u32 destination,int link)
{
    u32 delta=destination-site-4,sign=(delta>>24)&1u;
    return (0xf000u|(sign<<10)|((delta>>12)&0x3ffu)) |
        (((link ? 0xd000u : 0x9000u)|((1u^((delta>>23)&1u)^sign)<<13)|((1u^((delta>>22)&1u)^sign)<<11)|
          ((delta>>1)&0x7ffu))<<16);
}

static u32 fcl_code_word(u32 address)
{
    if (!(address&3u)) return WORD(address);
    return (u32)FCL_HALF(address)|((u32)FCL_HALF(address+2u)<<16);
}

static int fcl_same(u32 address,u32 value)
{
    return fcl_code_word(address)==value && fcl_code_word(fcl_alias(address))==value;
}

static void fcl_write_site(u32 address,u32 value)
{
    u32 writable=fcl_alias(address);
    /* Both cores are in the patch transaction, with interrupts masked. */
    if (writable&3u) {
        FCL_HALF(writable)=(unsigned short)value;
        FCL_HALF(writable+2u)=(unsigned short)(value>>16);
    } else {
        WORD(writable)=value;
    }
    fcl_publish(writable,4);
}

enum inline_kind { CALL, ENTRY, REPLACE };

static enum z72_inline_result fcl_modify(const struct z72_inline_site *patch,u32 target,int install,enum inline_kind kind)
{
    const u32 site=patch->site,island=patch->island;
    const u32 branch_kind=patch->original&0xd000f800u;
    const int narrow_prologue=(patch->original&0xff00ff00u)==0x4600b500u;
    if (!(target&1u) || (site&1u) || (island&7u) || !fcl_code_table() ||
        !fcl_mapped(site) || !fcl_mapped(site+7u) || !fcl_mapped(island) || !fcl_mapped(island+7u) ||
        (kind==CALL && branch_kind!=0xd000f000u) ||
        (kind==ENTRY && (patch->original&0xffffu)!=0xe92du && branch_kind!=0x9000f000u && !narrow_prologue))
        return Z72_INLINE_MISMATCH;

    /* The entire checked code cache fits within the signed fcl_branch range. */
    const u32 redirect=fcl_branch(site,island,kind==CALL);
    const u32 previous=install ? patch->original : redirect;
    const u32 next=install ? redirect : patch->original;
    if (__atomic_exchange_n(&fcl_busy,1,__ATOMIC_ACQUIRE)) return Z72_INLINE_BUSY;
    u32 saved=fcl_mask_interrupts();
    u32 token=(++fcl_sequence)<<3;
    enum z72_inline_result result=Z72_INLINE_BUSY;
    if (fcl_park(token)) {
        result=Z72_INLINE_MISMATCH;
        int bridge=fcl_same(island,LOAD_PC) && fcl_same(island+4u,target);
        if (fcl_same(site,previous) && fcl_same(site+4u,patch->continuation) &&
            (bridge || (install && fcl_same(island,0) && fcl_same(island+4u,0)))) {
            if (!bridge) {
                WORD(fcl_alias(island+4u))=target;
                WORD(fcl_alias(island))=LOAD_PC;
                fcl_publish(fcl_alias(island),8);
                bridge=fcl_same(island,LOAD_PC) && fcl_same(island+4u,target);
            }
            if (bridge) {
                fcl_write_site(site,next);
                if (fcl_same(site,next)) result=Z72_INLINE_READY;
                else fcl_write_site(site,previous);
            }
        }
        /* The fcl_branch island lives with the callback. A peer interrupted
         * after taking the fcl_branch can still finish it after restoration. */
        __atomic_store_n(&fcl_state,token|RELEASE,__ATOMIC_RELEASE);
        while (__atomic_load_n(&fcl_state,__ATOMIC_ACQUIRE)!=(token|FINISHED)) {}
    }
    fcl_restore_interrupts(saved);
    __atomic_store_n(&fcl_busy,0,__ATOMIC_RELEASE);
    return result;
}

static enum z72_inline_result z72_inline_call_install(const struct z72_inline_site *site,u32 target)
{
    return fcl_modify(site,target,1,CALL);
}

#undef FCL_HALF
#endif
