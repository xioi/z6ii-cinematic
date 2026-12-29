/* SPDX-License-Identifier: MIT */
#ifndef Z62_INFO_PAGE_H
#define Z62_INFO_PAGE_H
#include "z62.h"
#include "resource_ids.h"
#include "info_bitmap.h"
#include "feature_labels.h"

#define Z62_INFO_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))
#define Z62_INFO_LANGUAGES 36u
#if Z62_WITH_MENU_LOCALE
/* The locale build reserves the INFO rows in the shared feature catalog, so
 * the localizer's text table already supplies these IDs. */
#define Z62_INFO_FIRST_TEXT Z62_LABEL_INFO_TITLE
#else
#define Z62_INFO_FACTORY_TEXTS Z62_NATIVE_TEXT_FACTORY_END
#define Z62_INFO_FIRST_TEXT Z62_NATIVE_TEXT_INFO_BASE
#define Z62_INFO_LABEL_COUNT 8u
#define Z62_INFO_TOTAL_TEXTS (Z62_INFO_FIRST_TEXT+Z62_INFO_LABEL_COUNT)
#define Z62_INFO_STYLE_TEMPLATE 0x2cbu
#define Z62_INFO_LATIN_STYLE 6u
#endif
#define Z62_INFO_PAGE_LABEL_COUNT 7u
#define Z62_INFO_EVENTS 15u
#define Z62_INFO_CONTROL_EVENTS 13u
#define Z62_INFO_BACK_EVENT 29u

#if !Z62_WITH_MENU_LOCALE
static const unsigned short z62_info_title[]=u"INFO";
static const unsigned short z62_info_author[]=u"z6ii-cinematic by Yorei Puewwoc";
static const unsigned short z62_info_url[]=u"github.com/xioi/z6ii-cinematic";
static const unsigned short z62_info_disc1[]=u"This patch is free to use, paid secondary";
static const unsigned short z62_info_disc2[]=u"distribution is strictly prohibited";
static const unsigned short z62_info_blank[]=u"";
static const unsigned short z62_info_raw_log[]=u"RAW LOG(REC)";
static const unsigned short *const z62_info_labels[Z62_INFO_LABEL_COUNT]={
    z62_info_title,z62_info_author,z62_info_url,z62_info_disc1,z62_info_disc2,
    z62_info_blank,z62_info_blank,z62_info_raw_log
};
static const z62_u32 z62_info_styles[Z62_INFO_LABEL_COUNT]={
    0u,Z62_INFO_LATIN_STYLE,Z62_INFO_LATIN_STYLE,Z62_INFO_LATIN_STYLE,
    Z62_INFO_LATIN_STYLE,Z62_INFO_LATIN_STYLE,Z62_INFO_LATIN_STYLE,0u
};
#endif /* !Z62_WITH_MENU_LOCALE */

struct z62_info_page {
    z62_u32 header[6],text[Z62_INFO_PAGE_LABEL_COUNT+2u][8];
    z62_u32 row[7],map[1];
    z62_u32 events[Z62_INFO_EVENTS][4];
    z62_u32 callbacks[5];
};
static struct z62_info_page z62_info_page;
static z62_u32 z62_info_prepared;
static z62_u32 z62_info_page_slot;
static z62_u32 z62_info_locale_ready;

#if !Z62_WITH_MENU_LOCALE
static z62_u32 z62_info_copy_text(unsigned short *dst,const unsigned short *src)
{
    z62_u32 n=0;
    while(src[n]) { dst[n]=src[n]; ++n; }
    return n;
}

static z62_u32 z62_info_locale_install(void)
{
    volatile z62_u32 *lroots=(volatile z62_u32 *)0xc1d60b68u;
    if(lroots[0]!=0x116c1ffcu || lroots[1]!=0x11081940u ||
       lroots[2]!=0x116c1f6cu || lroots[3]!=0x116c208cu) return 3u;
    const unsigned char *const *texts=(const unsigned char *const *)lroots[0];
    const unsigned char *styles_src=(const unsigned char *)lroots[1];
    const z62_u32 *const *offsets=(const z62_u32 *const *)lroots[2];
    const unsigned char *const *attrs=(const unsigned char *const *)lroots[3];
    z62_u32 text_bytes=0;
    for(z62_u32 i=0;i<Z62_INFO_LABEL_COUNT;++i) {
        z62_u32 n=0;
        while(z62_info_labels[i][n]) ++n;
        text_bytes+=n*sizeof(unsigned short);
    }
    const z62_u32 offsets_bytes=Z62_INFO_LANGUAGES*(Z62_INFO_TOTAL_TEXTS+1u)*sizeof(z62_u32);
    const z62_u32 attrs_bytes=Z62_INFO_LANGUAGES*Z62_INFO_TOTAL_TEXTS;
    z62_u32 bytes=Z62_INFO_LANGUAGES*2u*sizeof(z62_u32)+offsets_bytes+
                  Z62_INFO_TOTAL_TEXTS+attrs_bytes+text_bytes+16u;
    z62_u32 base=Z62_INFO_CALL(0x1034c1f1u,z62_u32,z62_u32,z62_u32)(bytes,0u);
    if(!base) return 2u;
    z62_u32 *offset_ptrs=(z62_u32 *)base;
    z62_u32 *attr_ptrs=offset_ptrs+Z62_INFO_LANGUAGES;
    unsigned char *cursor=(unsigned char *)(attr_ptrs+Z62_INFO_LANGUAGES);
    z62_u32 *offset_mem=(z62_u32 *)cursor;
    cursor+=offsets_bytes;
    unsigned char *styles=cursor;
    cursor+=Z62_INFO_TOTAL_TEXTS;
    unsigned char *attr_mem=cursor;
    cursor+=attrs_bytes;
    unsigned short *text_buffer=(unsigned short *)cursor;
    const unsigned short *label_ptr[Z62_INFO_LABEL_COUNT];
    z62_u32 lengths[Z62_INFO_LABEL_COUNT];
    for(z62_u32 i=0;i<Z62_INFO_LABEL_COUNT;++i) {
        label_ptr[i]=text_buffer;
        lengths[i]=z62_info_copy_text(text_buffer,z62_info_labels[i]);
        text_buffer+=lengths[i];
    }
    for(z62_u32 i=0;i<Z62_INFO_FACTORY_TEXTS;++i) styles[i]=styles_src[i];
    styles[Z62_INFO_FACTORY_TEXTS]=styles_src[Z62_INFO_STYLE_TEMPLATE];
    for(z62_u32 i=0;i<Z62_INFO_LABEL_COUNT;++i) styles[Z62_INFO_FIRST_TEXT+i]=z62_info_styles[i];
    for(z62_u32 lang=0;lang<Z62_INFO_LANGUAGES;++lang) {
        unsigned char *attr=attr_mem+lang*Z62_INFO_TOTAL_TEXTS;
        const unsigned char *asrc=attrs[lang];
        for(z62_u32 i=0;i<Z62_INFO_FACTORY_TEXTS;++i) attr[i]=asrc[i];
        attr[Z62_INFO_FACTORY_TEXTS]=asrc[Z62_INFO_STYLE_TEMPLATE];
        for(z62_u32 i=0;i<Z62_INFO_LABEL_COUNT;++i)
            attr[Z62_INFO_FIRST_TEXT+i]=asrc[Z62_INFO_STYLE_TEMPLATE];
        attr_ptrs[lang]=(z62_u32)attr;
        z62_u32 *off=offset_mem+lang*(Z62_INFO_TOTAL_TEXTS+1u);
        const z62_u32 *osrc=offsets[lang];
        for(z62_u32 i=0;i<=Z62_INFO_FACTORY_TEXTS;++i) off[i]=osrc[i];
        for(z62_u32 i=0;i<Z62_INFO_LABEL_COUNT;++i) {
            off[Z62_INFO_FIRST_TEXT+i]=(z62_u32)((unsigned long)label_ptr[i]-(unsigned long)texts[lang]);
            if(i+1u<Z62_INFO_LABEL_COUNT)
                off[Z62_INFO_FIRST_TEXT+i+1u]=(z62_u32)((unsigned long)(label_ptr[i]+lengths[i])-(unsigned long)texts[lang]);
        }
        off[Z62_INFO_TOTAL_TEXTS]=(z62_u32)((unsigned long)(label_ptr[Z62_INFO_LABEL_COUNT-1]+lengths[Z62_INFO_LABEL_COUNT-1])-(unsigned long)texts[lang]);
        offset_ptrs[lang]=(z62_u32)off;
    }
    __asm__ volatile("dmb sy" ::: "memory");
    lroots[1]=(z62_u32)styles;
    lroots[2]=(z62_u32)offset_ptrs;
    lroots[3]=(z62_u32)attr_ptrs;
    __asm__ volatile("dmb sy" ::: "memory");
    return 0;
}

static z62_u32 z62_info_locale_ensure(void)
{
    if(z62_info_locale_ready) return 0;
    z62_u32 result=z62_info_locale_install();
    if(!result) z62_info_locale_ready=1;
    return result;
}
#endif /* !Z62_WITH_MENU_LOCALE */

#if Z62_WITH_LOADED_INDICATOR
static z62_u32 z62_info_page_prepare(void)
{
    if(z62_info_prepared) return 0;
    const z62_u32 *bh=(const z62_u32 *)Z62_HOOK_INFO_TEMPLATE;
    if(bh[0]!=8u || bh[1]!=0x118825fcu || bh[2]!=0x117c9f4cu ||
       bh[3]!=0x117dd184u || bh[4]!=0x118179d4u || bh[5]!=0x10001u) return 5u;
#if Z62_WITH_MENU_LOCALE
    if(!z62_labels_ready) return 3u;
#else
    z62_u32 r=z62_info_locale_ensure();
    if(r) return r;
#endif
    for(z62_u32 i=0;i<6u;++i) z62_info_page.header[i]=bh[i];
    const z62_u32 (*text)[8]=(const z62_u32 (*)[8])bh[2];
    for(z62_u32 j=0;j<8u;++j) z62_info_page.text[0][j]=text[0][j];
    z62_info_page.text[0][0]=Z62_INFO_FIRST_TEXT;
    for(z62_u32 i=1u;i<Z62_INFO_PAGE_LABEL_COUNT;++i) {
        for(z62_u32 j=0;j<8u;++j) z62_info_page.text[i][j]=text[1][j];
        z62_info_page.text[i][0]=Z62_INFO_FIRST_TEXT+i;
        z62_info_page.text[i][2]=text[1][2];
        z62_u32 top=0x76u+(i-1u)*0x34u;
        z62_info_page.text[i][4]=(top<<16)|0x004eu;
        z62_info_page.text[i][5]=((top+0x28u)<<16)|0x02b8u;
        z62_info_page.text[i][7]=0x0a9a0000u+(i-1u)*0x10000u;
    }
    const z62_u32 *tail=(const z62_u32 *)0x116d72bcu;
    for(z62_u32 j=0;j<16u;++j)
        z62_info_page.text[Z62_INFO_PAGE_LABEL_COUNT+j/8u][j%8u]=tail[j];
    const z62_u32 *row=(const z62_u32 *)bh[3];
    for(z62_u32 i=0;i<7u;++i) z62_info_page.row[i]=row[i];
    z62_info_page.row[1]=z62_info_page.row[2]=0xffffu;
    z62_info_page.row[6]=Z62_ROW_ID_INFO;
    const z62_u32 (*events)[4]=(const z62_u32 (*)[4])*(const z62_u32 *)bh[4];
    for(z62_u32 i=0;i<Z62_INFO_CONTROL_EVENTS;++i)
        for(z62_u32 j=0;j<4u;++j) z62_info_page.events[i][j]=events[i][j];
    for(z62_u32 i=0;i<2u;++i)
        for(z62_u32 j=0;j<4u;++j)
            z62_info_page.events[Z62_INFO_CONTROL_EVENTS+i][j]=events[Z62_INFO_BACK_EVENT+i][j];
    z62_info_page.map[0]=(z62_u32)z62_info_page.events;
    z62_info_page.header[2]=(z62_u32)z62_info_page.text;
    z62_info_page.header[3]=(z62_u32)z62_info_page.row;
    z62_info_page.header[4]=(z62_u32)z62_info_page.map;
    for(z62_u32 i=0;i<5u;++i) z62_info_page.callbacks[i]=0;
    z62_info_page.callbacks[2]=((const z62_u32 *)0x1096e598u)[2];
    z62_info_page_slot=Z62_INFO_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2u,0u);
    __asm__ volatile("dmb sy" ::: "memory");
    z62_info_prepared=1;
    return 0;
}

static z62_u32 z62_info_page_open(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    if(!z62_info_prepared || !z62_info_page_slot) return 1;
    z62_u32 container=Z62_INFO_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2u,1u);
    if(!container || *(const z62_u32 *)container!=0x00010002u) return 1;
    volatile z62_u32 *p=(volatile z62_u32 *)z62_info_page_slot;
    p[1]=container;
    p[4]=(z62_u32)z62_info_page.callbacks;
    p[10]=(z62_u32)z62_info_page.header;
    *(volatile unsigned short *)(z62_info_page_slot+0x16u)=0;
    *(volatile unsigned short *)(z62_info_page_slot+0x18u)=0;
    __asm__ volatile("dmb sy" ::: "memory");
    p[0]=2u;
    Z62_INFO_CALL(0x1063dd8bu,void,z62_u32,z62_u32)(2u,0u);
    return 0;
}

#define Z62_INFO_SAMPLES 10u
static const unsigned short z62_info_sample_pos[Z62_INFO_SAMPLES][2]={
    {83u,334u},{136u,334u},{196u,334u},{246u,334u},{304u,334u},{375u,334u},
    {81u,386u},{122u,386u},{176u,386u},{218u,386u}
};
static int z62_info_overlay_present(const z62_u32 *fb)
{
    for(z62_u32 i=0;i<Z62_INFO_SAMPLES;++i) {
        z62_u32 px=fb[(z62_u32)z62_info_sample_pos[i][1]*720u+z62_info_sample_pos[i][0]];
        unsigned r=px&0xffu,g=(px>>8)&0xffu,b=(px>>16)&0xffu;
        if(r!=g || g!=b || r<=150u) return 0;
    }
    return 1;
}

static void z62_info_draw(z62_u32 *fb,const unsigned char *bitmap,
                          unsigned short w,unsigned short h,unsigned x0,unsigned y0)
{
    if(x0+w>720u || y0+h>480u) return;
    for(unsigned y=0;y<h;++y) {
        const unsigned char *src=bitmap+(unsigned)y*w;
        z62_u32 *dst=fb+((unsigned)y0+y)*720u+x0;
        for(unsigned x=0;x<w;++x) {
            unsigned a=src[x];
            if(!a) continue;
            dst[x]=0xff000000u|(a<<16)|(a<<8)|a;
        }
    }
}

static void z62_info_paint(void)
{
    if(!z62_info_prepared || !z62_info_page_slot) return;
    const volatile z62_u32 *p=(const volatile z62_u32 *)z62_info_page_slot;
    if(p[4]!=(z62_u32)z62_info_page.callbacks || !p[9]) return;
    const unsigned short *size=Z62_INFO_CALL(0x1063839bu,const unsigned short *,z62_u32)(0u);
    if(!size || size[0]!=720u || size[1]!=480u) return;
    z62_u32 layer=Z62_INFO_CALL(0x103c81a7u,z62_u32,z62_u32)(*(volatile z62_u32 *)(0xc181d3a8u+4u));
    if(!layer) return;
    z62_u32 *fb=(z62_u32 *)(unsigned long)layer;
    if(z62_info_overlay_present(fb)) return;
    z62_info_draw(fb,module_config_info_zh1,module_config_info_zh1_w,module_config_info_zh1_h,75u,324u);
    z62_info_draw(fb,module_config_info_zh2,module_config_info_zh2_w,module_config_info_zh2_h,75u,376u);
}
#endif
#endif
