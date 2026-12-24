/* SPDX-License-Identifier: MIT */
#ifndef Z62_FEATURE_LABELS_H
#define Z62_FEATURE_LABELS_H
#include "z62.h"
#if Z62_WITH_GRID || defined(Z62_BATTERY_PERCENT) || Z62_EXPORT_LOG
#include "menu_golden_font.h"
#define Z62_LABEL_FONT 1
#endif

/* Keep the stock end offset intact. The intervening ID is never assigned. */
enum {
    Z62_BANKS=36, Z62_TEMPLATE=0x2cb, Z62_STOCK_END=0x9e4,
#define LABEL(number,key,en,cn,tw) Z62_LABEL_##key,
#include "menu_labels.def"
#undef LABEL
    Z62_LABEL_END
};

/* Adjacent UTF-16 literals form three packed banks. Other languages share English. */
#define LABEL(number,key,en,cn,tw) u##en
static const unsigned short z62_en[]=
#include "menu_labels.def"
;
#undef LABEL
#define LABEL(number,key,en,cn,tw) u##cn
static const unsigned short z62_cn[]=
#include "menu_labels.def"
;
#undef LABEL
#define LABEL(number,key,en,cn,tw) u##tw
static const unsigned short z62_tw[]=
#include "menu_labels.def"
;
#undef LABEL
static const unsigned char z62_lengths[][3]={
#define LABEL(number,key,en,cn,tw) {sizeof(u##en)-2,sizeof(u##cn)-2,sizeof(u##tw)-2},
#include "menu_labels.def"
#undef LABEL
};

struct z62_label_storage {
    z62_u32 *indices[Z62_BANKS];
    unsigned char *attributes[Z62_BANKS];
    z62_u32 index[Z62_BANKS][Z62_LABEL_END+1];
    unsigned char attr[Z62_BANKS][Z62_LABEL_END],style[Z62_LABEL_END];
#if Z62_LABEL_FONT
    struct z62_golden_font font;
#endif
};
static struct z62_label_storage z62_labels;
static z62_u32 z62_labels_ready;

static void *z62_label_copy(void *dst,const void *src,z62_u32 bytes)
{
    unsigned char *d=dst;
    const unsigned char *s=src;
    for(z62_u32 i=0;i<bytes;++i) d[i]=s[i];
    return dst;
}

/* Z6II C 1.70. Keep ROM text bases, extend only the indices and metadata.
 * No allocator or file access. Publish before installing any menu rows. */
static void z62_labels_install(void)
{
    volatile z62_u32 *roots=(volatile z62_u32 *)0xc1d60b68u;
    const z62_u32 *texts=(const z62_u32 *)0x116c1ffcu;
    const unsigned char *styles=(const unsigned char *)0x11081940u;
    const z62_u32 *const *offsets=(const z62_u32 *const *)0x116c1f6cu;
    const unsigned char *const *attrs=(const unsigned char *const *)0x116c208cu;
    if(roots[0]!=(z62_u32)texts || roots[1]!=(z62_u32)styles ||
       roots[2]!=(z62_u32)offsets || roots[3]!=(z62_u32)attrs) return;
#if Z62_LABEL_FONT
    if(!z62_golden_font_ready()) return;
#endif
    struct z62_label_storage *s=&z62_labels;
    z62_label_copy(s->style,styles,Z62_STOCK_END);
    for(z62_u32 id=Z62_STOCK_END;id<Z62_LABEL_END;++id)
        s->style[id]=styles[Z62_TEMPLATE];
#if Z62_LABEL_FONT
    z62_golden_font_prepare(&s->font,z62_label_copy,styles[Z62_TEMPLATE]);
#if Z62_EXPORT_LOG
    s->style[Z62_LABEL_LOG]=Z62_GOLDEN_STYLE;
#endif
#ifdef Z62_BATTERY_PERCENT
    s->style[Z62_LABEL_BATTERY]=Z62_GOLDEN_STYLE;
#endif
#if Z62_WITH_GRID
    s->style[Z62_LABEL_GOLDEN]=Z62_GOLDEN_STYLE;
#endif
#endif
    for(z62_u32 lang=0;lang<Z62_BANKS;++lang) {
        z62_u32 bank=lang==8 ? 1 : lang==9 ? 2 : 0;
        const unsigned short *text=bank==1 ? z62_cn : bank==2 ? z62_tw : z62_en;
        z62_u32 *index=s->indices[lang]=s->index[lang];
        unsigned char *attr=s->attributes[lang]=s->attr[lang];
        z62_label_copy(index,offsets[lang],(Z62_STOCK_END+1)*sizeof(*index));
        z62_label_copy(attr,attrs[lang],Z62_STOCK_END);
        attr[Z62_STOCK_END]=attrs[lang][Z62_TEMPLATE];
        z62_u32 pos=(z62_u32)text-texts[lang];
        for(z62_u32 id=Z62_STOCK_END+1;id<Z62_LABEL_END;++id) {
            index[id]=pos;
            pos+=z62_lengths[id-Z62_STOCK_END-1][bank];
            attr[id]=attrs[lang][Z62_TEMPLATE];
        }
        index[Z62_LABEL_END]=pos;
    }
    __asm__ volatile("dmb sy" ::: "memory");
#if Z62_LABEL_FONT
    z62_golden_font_publish(&s->font);
    __asm__ volatile("dmb sy" ::: "memory");
#endif
    roots[1]=(z62_u32)s->style;
    roots[2]=(z62_u32)s->indices;
    roots[3]=(z62_u32)s->attributes;
    __asm__ volatile("dmb sy" ::: "memory");
    z62_labels_ready=1;
}

static inline void z62_localize_row(z62_u32 row[7],z62_u32 id)
{
    row[0]=id;
    row[4]&=~0x200u; /* Drop dynamic ASCII, preserve value and layout flags. */
}
#endif
