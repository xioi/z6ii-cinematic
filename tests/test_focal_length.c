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
#include "../z62_extensions/plugins/focal_length.c"

static u32 query(u32 key)
{
    assert(key==0x2014 || key==0x2001);
    return key==0x2014 ? lens : sample;
}
static u32 yes(void) { return 1; }
static u32 no(void) { return 0; }
static u32 hidden(u32 id) { assert(id==60 && BYTE(FOCAL_CONTROL)); return excluded; }
static u32 visible(u32 id) { assert(id==60); return 0; }
static void layout(u32 id) { assert(id==60); }
static void prepare(u32 id,u32 item) { assert(id==60 && !item); }
static void paint(u32 kind,u32 id,u32 item,const char *text,u32 style)
{
    assert(kind==19 && id==60 && !item && style==(output==4 ? 0x2f8u : 1u));
    assert(WORD(OBJECT+0x40)==0x2ed);
    strcpy((char *)TEXT,text);
    ++paints;
}
#define FN(x) ((void (*)(void))(x))
static void (*resolve(u32 address))(void)
{
    switch(address) {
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
    WORD(0xc2028884+4)=TEXT;
    focal_before=1;
    focal_update(); assert(!paints);
    BYTE(FOCAL_DESCRIPTOR+0x28)=1;
    focal_update(); assert(paints==1 && !strcmp(focal_text,"35mm"));
    sample=0; focal_update(); assert(paints==1);
    sample=245; pending=1; focal_update(); assert(paints==1);
    pending=0; page=0; focal_update(); assert(paints==1);
    page=LIVE; excluded=1; focal_update(); assert(paints==1);
    excluded=0; focal_update(); assert(paints==2 && !strcmp(focal_text,"24.5mm"));
    BYTE(TEXT)=0; focal_update(); assert(paints==3);
    output=4; focal_update(); assert(paints==3);
    focal_before=4; focal_update(); assert(paints==4);
    WORD(SHOOTING_MODE)=focal_mode=1;
    BYTE(DISPLAY_SNAPSHOT+0x1a7)=2; focal_update(); assert(paints==5);
    lens=0; focal_update(); assert(!BYTE(FOCAL_CONTROL+1) && !sampled_focal);
    lens=3; sample=0; focal_update(); assert(paints==5);
    sample=500; focal_update(); assert(paints==6);
    sample=~0u; focal_update(); assert(!BYTE(FOCAL_CONTROL+1));
    sample=850; focal_update(); enabled=0; focal_update(); assert(!focal_object && !sampled_focal);
    enabled=1; focal_update(); assert(paints==8);
    WORD(DISPLAY_SNAPSHOT+0x31c)=WORD(DISPLAY_SNAPSHOT+0x370)=1;
    focal_update(); assert(!focal_object && BYTE(FOCAL_CONTROL+1) && paints==8);
    puts("Focal length tests passed");
}
