/* SPDX-License-Identifier: MIT
 * Linux host test. Build with clang -no-pie -Wno-pointer-to-int-cast
 * -Wno-int-to-pointer-cast tests/test_focal_length.c -o /tmp/focal
 * The mapped ranges are private anonymous pages in this process only.
 */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

typedef uint32_t u32;
#define WORD(a) (*(volatile u32 *)(uintptr_t)(a))
#define BYTE(a) (*(volatile unsigned char *)(uintptr_t)(a))
#define CALL(a,r,...) ((r (*)(__VA_ARGS__))resolve(a))

enum { SHOOTING_MODE=0xc253dab8u, DISPLAY_SNAPSHOT=0xc202bf40u,
       LIVE=1, EVF_OUTPUT=4, OBJECT=0xc1801000u, TEXT=0xc1802000u };
static u32 enabled=1, output=1, page=LIVE, pending, lens=1, sample=350, paints, excluded;
static u32 focal_enabled(void) { return enabled; }
static u32 active_live_output(void) { return output; }
static u32 current_page(void) { return page; }
static u32 display_work_pending(void) { return pending; }
static int ram_words(u32 p,u32 count)
{ return p>=0xc1800000u && p<=0xd0000000u-count*4 && !(p&3u); }
static void (*resolve(u32 address))(void);
#define FOCAL_HOST_TEST 1
#include "../z62_extensions/sdk/resource_ids.h"
enum { APP_CURRENT=0xc1821b4c, APP_ROOTS=0xc202f7e4, LIVE_APP=0xc1821b50,
       MENU_REQUEST=0xc181dae8, ACTIVE_OUTPUT_BITS=0xc181d3cc };
#include "../z62_extensions/plugins/focal_length.c"
static u32 installations;
static enum z72_inline_result z72_inline_call_install(const struct z72_inline_site *site,u32 target)
{
    assert(target && site && (site==&focal_submit_site || site==&focal_visibility_site));
    ++installations;
    return Z72_INLINE_READY;
}


static u32 query(u32 key)
{
    assert(key==0x2014 || key==0x2001);
    return key==0x2014 ? lens : sample;
}
static u32 yes(void) { return 1; }
static u32 no(void) { return 0; }
static u32 hidden(u32 id) { assert(id==60 && BYTE(FOCAL_CONTROL)); return excluded; }
static u32 visible(u32 id) { assert(id==60); return 0; }
static unsigned layouts;
static void layout(u32 id) { assert(id==60); ++layouts; }
static void prepare(u32 id,u32 item) { assert(id==60 && !item); }
static void paint(u32 kind,u32 id,u32 item,const char *text,u32 style)
{
    assert(kind==19 && id==60 && !item && style==(output==4 ? 0x2f8u : 1u));
    assert(WORD(OBJECT+0x40)==0x2ed);
    WORD(OBJECT+0x28)=1;
    WORD(OBJECT+8)=BYTE(FOCAL_CONTROL+0x2c);
    WORD(OBJECT+0xc)=2;
    WORD(0xc2028884u+12*WORD(OBJECT+8)+8)=output==4 ? 9 : 7;
    strcpy((char *)TEXT,text);
    ++paints;
}
#define FN(x) ((void (*)(void))(x))
static void (*resolve(u32 address))(void)
{
    switch(address) {
    case 0x10623dad: return FN(no);
    case 0x106373cb: return FN(query);
    case 0x105260d7: return FN(yes);
    case 0x10525b1d: return FN(hidden);
    case 0x10554cff: case 0x105254ab: return FN(no);
    case 0x10557d4b: return FN(visible);
    case 0x10557d17: case 0x10525c35: return FN(layout);
    case 0x105260df: return FN(prepare);
    case 0x103fc845: return FN(sprintf);
    case 0x105268d5: return FN(paint);
    default: assert(0);
    }
}
static void region(uintptr_t addr,size_t size)
{
    assert(mmap((void *)addr,size,PROT_READ|PROT_WRITE,
                MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==(void *)addr);
}
int main(void)
{
    region(0x1094e000,8192);
    region(0xc1800000,0x1000000);
    WORD(0x1094f8bc)=FOCAL_DESCRIPTOR;
    WORD(0x1094e9c8)=0x1052aee3;
    WORD(FOCAL_DESCRIPTOR+0x2c)=FOCAL_CONTROL;
    WORD(FOCAL_CONTROL+0x24)=OBJECT;
    BYTE(FOCAL_CONTROL+0x2c)=61;
    BYTE(0xc181dc48u+38)=7;
    BYTE(0xc181dc48u+39)=9;
    WORD(0xc2028884u+12*61+4)=TEXT;
    WORD(APP_ROOTS)=LIVE_APP;
    WORD(ACTIVE_OUTPUT_BITS)=1;
    WORD(OBJECT+0x40)=0x2ed;
    focal_before_live(); focal_after_live(); assert(!installations);
    BYTE(FOCAL_DESCRIPTOR+0x28)=1;
    enabled=0;
    focal_before_live(); focal_after_live(); assert(!installations);
    enabled=1;
    focal_before_live(); assert(installations==2 && focal_pair_ready());
    BYTE(FOCAL_CONTROL)=1; BYTE(FOCAL_CONTROL+1)=0;
    assert(!focal_visibility(60) && BYTE(FOCAL_CONTROL+1));
    submit_native_focal(19,60,0,"0mm",1);
    assert(!strcmp((char*)TEXT,"35mm"));
    WORD(OBJECT+0x44)=0;
    submit_native_focal(19,60,0,"0mm",1);
    assert(WORD(OBJECT+0x44)==1 && paints==1 && focal_reuses==1);
    focal_after_live(); assert(paints==1);
    unsigned old=layouts, initial=paints;
    for(u32 mm=24;mm<=200;mm++) {
        sample=mm*10;
        focal_before_live();
        BYTE(FOCAL_CONTROL+1)=0;
        focal_visibility(60);
        assert(BYTE(FOCAL_CONTROL+1));
        submit_native_focal(19,60,0,"0mm",1);
        focal_after_live();
        char expected[16]; sprintf(expected,"%umm",mm);
        assert(!strcmp((char*)TEXT,expected));
    }
    assert(paints==initial+177 && old==layouts && installations==2);
    sample=245; output=WORD(ACTIVE_OUTPUT_BITS)=4;
    focal_before_live(); submit_native_focal(19,60,0,"0mm",0x2f8); focal_after_live();
    assert(!strcmp((char*)TEXT,"24.5mm"));
    sample=0; focal_before_live(); focal_after_live(); assert(focal_value==245);
    WORD(SHOOTING_MODE)=1; BYTE(DISPLAY_SNAPSHOT+0x1a7)=2;
    sample=500; focal_before_live(); focal_after_live(); assert(focal_value==500);
    lens=0; focal_before_live(); focal_after_live(); assert(!BYTE(FOCAL_CONTROL+1) && !focal_object);
    lens=1; sample=350; BYTE(FOCAL_CONTROL)=1;
    WORD(MENU_REQUEST)=1; focal_visibility(60); assert(!BYTE(FOCAL_CONTROL+1));
    WORD(MENU_REQUEST)=0; page=0; focal_visibility(60); assert(!BYTE(FOCAL_CONTROL+1)); page=LIVE;
    WORD(DISPLAY_SNAPSHOT+0x31c)=WORD(DISPLAY_SNAPSHOT+0x370)=1;
    focal_visibility(60); assert(!BYTE(FOCAL_CONTROL+1));
    submit_native_focal(19,60,0,"PZ",0x2f8); assert(!strcmp((char*)TEXT,"PZ"));
    WORD(DISPLAY_SNAPSHOT+0x31c)=WORD(DISPLAY_SNAPSHOT+0x370)=0;
    enabled=0; focal_visibility(60); assert(!BYTE(FOCAL_CONTROL+1));
    enabled=1; focal_visibility_hook=Z72_INLINE_MISMATCH;
    focal_visibility(60); assert(!BYTE(FOCAL_CONTROL+1));
    submit_native_focal(19,60,0,"stock",0x2f8); assert(!strcmp((char*)TEXT,"stock"));
    puts("PASS 177 zoom steps, native visibility and submit, same-value reuse, EVF, movie, disconnect, PZ, menu, paired fallback");
}
