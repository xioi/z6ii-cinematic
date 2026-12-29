/* SPDX-License-Identifier: MIT */
#ifndef Z62_FEATURE_LABELS_H
#define Z62_FEATURE_LABELS_H
#include "z62.h"

#ifndef Z62_WITH_MENU_LOCALE
#define Z62_WITH_MENU_LOCALE 0
#endif

#if Z62_WITH_MENU_LOCALE

#if Z62_WITH_GRID || defined(Z62_BATTERY_PERCENT)
#include "menu_golden_font.h"
#define Z62_LABEL_FONT 1
#endif

/* Static catalog IDs start after the 0x9e4-entry stock table.  ID
 * Z62_LABEL_END is an unused gap between the static catalog and the dynamic
 * area so that dynamic strings can live in a separate BSS buffer while the
 * native offset table remains contiguous. */
#define Z62_LABEL_TEMPLATE 0x2cbu
#define Z62_LABEL_LATIN_STYLE 6u
#define Z62_LABEL_STOCK_END 0x9e4u
#define Z62_LABEL_DYNAMIC_ROWS 8u
#define Z62_LABEL_DYNAMIC_UNITS 64u

enum {
    Z62_LABEL_BANKS = 36,
    Z62_LABEL_STOCK = 0x9e4,
#define LABEL(number,key,en,cn,tw) Z62_LABEL_##key,
#include "menu_labels.def"
#undef LABEL
    Z62_LABEL_END,
    Z62_LABEL_DYNAMIC_GAP = Z62_LABEL_END,
    Z62_LABEL_DYNAMIC_FIRST,
    Z62_LABEL_TOTAL_END = Z62_LABEL_DYNAMIC_FIRST + Z62_LABEL_DYNAMIC_ROWS
};

/* Adjacent UTF-16 literals form three packed banks.  Other languages share
 * the English bank, matching the native locale table's three translation
 * groups (language 8 = Simplified Chinese, 9 = Traditional Chinese). */
#define LABEL(number,key,en,cn,tw) u##en
static const unsigned short z62_en[] =
#include "menu_labels.def"
;
#undef LABEL
#define LABEL(number,key,en,cn,tw) u##cn
static const unsigned short z62_cn[] =
#include "menu_labels.def"
;
#undef LABEL
#define LABEL(number,key,en,cn,tw) u##tw
static const unsigned short z62_tw[] =
#include "menu_labels.def"
;
#undef LABEL

static const unsigned short z62_label_lengths[][3] = {
#define LABEL(number,key,en,cn,tw) { (unsigned short)(sizeof(u##en)-2), (unsigned short)(sizeof(u##cn)-2), (unsigned short)(sizeof(u##tw)-2) },
#include "menu_labels.def"
#undef LABEL
};

struct z62_label_storage {
    z62_u32 *indices[Z62_LABEL_BANKS];
    unsigned char *attributes[Z62_LABEL_BANKS];
    z62_u32 index[Z62_LABEL_BANKS][Z62_LABEL_TOTAL_END + 1];
    unsigned char attr[Z62_LABEL_BANKS][Z62_LABEL_TOTAL_END];
    unsigned char style[Z62_LABEL_TOTAL_END];
    unsigned short dynamic_source[3][Z62_LABEL_DYNAMIC_ROWS][Z62_LABEL_DYNAMIC_UNITS];
    unsigned short dynamic_packed[3][Z62_LABEL_DYNAMIC_ROWS * Z62_LABEL_DYNAMIC_UNITS];
    unsigned char dynamic_length[3][Z62_LABEL_DYNAMIC_ROWS];
#ifdef Z62_LABEL_FONT
    struct z62_golden_font font;
#endif
};

static struct z62_label_storage z62_labels;
static z62_u32 z62_labels_ready;

static void *z62_label_copy(void *dst, const void *src, z62_u32 bytes)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    for (z62_u32 i = 0; i < bytes; ++i) d[i] = s[i];
    return dst;
}

static z62_u32 z62_label_bank(z62_u32 language)
{
    return language == 8 ? 1u : language == 9 ? 2u : 0u;
}

static void z62_labels_pack_dynamic(void)
{
    struct z62_label_storage *s = &z62_labels;
    for (z62_u32 bank = 0; bank < 3u; ++bank) {
        z62_u32 used = 0;
        for (z62_u32 row = 0; row < Z62_LABEL_DYNAMIC_ROWS; ++row) {
            const unsigned short *source = s->dynamic_source[bank][row];
            z62_u32 length = 0;
            while (length + 1u < Z62_LABEL_DYNAMIC_UNITS && source[length]) {
                s->dynamic_packed[bank][used++] = source[length++];
            }
            s->dynamic_length[bank][row] = (unsigned char)length;
        }
    }
}

static void z62_labels_update_dynamic_offsets(void)
{
    struct z62_label_storage *s = &z62_labels;
    z62_u32 starts[3][Z62_LABEL_DYNAMIC_ROWS + 1];
    for (z62_u32 bank = 0; bank < 3u; ++bank) {
        z62_u32 offset = 0;
        for (z62_u32 row = 0; row < Z62_LABEL_DYNAMIC_ROWS; ++row) {
            starts[bank][row] = offset;
            offset += s->dynamic_length[bank][row];
        }
        starts[bank][Z62_LABEL_DYNAMIC_ROWS] = offset;
    }
    const z62_u32 *texts = (const z62_u32 *)0x116c1ffcu;
    for (z62_u32 language = 0; language < Z62_LABEL_BANKS; ++language) {
        z62_u32 bank = z62_label_bank(language);
        z62_u32 base = (z62_u32)s->dynamic_packed[bank] - texts[language];
        for (z62_u32 row = 0; row < Z62_LABEL_DYNAMIC_ROWS; ++row)
            s->index[language][Z62_LABEL_DYNAMIC_FIRST + row] =
                base + starts[bank][row] * 2u;
        s->index[language][Z62_LABEL_TOTAL_END] =
            base + starts[bank][Z62_LABEL_DYNAMIC_ROWS] * 2u;
    }
}

/* Install the static catalog and reserve the dynamic area.  The stock text
 * bases stay in ROM; only styles, offsets and attributes are replaced. */
static void z62_labels_install(void)
{
    struct z62_label_storage *s = &z62_labels;
    z62_labels_ready = 0;
    volatile z62_u32 *roots = (volatile z62_u32 *)0xc1d60b68u;
    const z62_u32 *texts = (const z62_u32 *)0x116c1ffcu;
    const unsigned char *styles = (const unsigned char *)0x11081940u;
    const z62_u32 *const *offsets = (const z62_u32 *const *)0x116c1f6cu;
    const unsigned char *const *attrs = (const unsigned char *const *)0x116c208cu;
    if (roots[0] != (z62_u32)texts || roots[1] != (z62_u32)styles ||
        roots[2] != (z62_u32)offsets || roots[3] != (z62_u32)attrs) return;
#ifdef Z62_LABEL_FONT
    if (!z62_golden_font_ready()) return;
#endif
    z62_label_copy(s->style, styles, Z62_LABEL_STOCK_END);
    for (z62_u32 id = Z62_LABEL_STOCK_END; id < Z62_LABEL_TOTAL_END; ++id)
        s->style[id] = styles[Z62_LABEL_TEMPLATE];
#ifdef Z62_LABEL_FONT
    z62_golden_font_prepare(&s->font, z62_label_copy, styles[Z62_LABEL_TEMPLATE]);
#ifdef Z62_BATTERY_PERCENT
    s->style[Z62_LABEL_BATTERY] = Z62_GOLDEN_STYLE;
#endif
#if Z62_WITH_GRID
    s->style[Z62_LABEL_GOLDEN] = Z62_GOLDEN_STYLE;
#endif
#endif
#if Z62_WITH_LOADED_INDICATOR
    s->style[Z62_LABEL_INFO_TITLE] = 0u;
    s->style[Z62_LABEL_INFO_AUTHOR] = Z62_LABEL_LATIN_STYLE;
    s->style[Z62_LABEL_INFO_URL] = Z62_LABEL_LATIN_STYLE;
    s->style[Z62_LABEL_INFO_DISC1] = Z62_LABEL_LATIN_STYLE;
    s->style[Z62_LABEL_INFO_DISC2] = Z62_LABEL_LATIN_STYLE;
    s->style[Z62_LABEL_INFO_BLANK1] = Z62_LABEL_LATIN_STYLE;
    s->style[Z62_LABEL_INFO_BLANK2] = Z62_LABEL_LATIN_STYLE;
#endif
    for (z62_u32 bank = 0; bank < 3u; ++bank)
        for (z62_u32 row = 0; row < Z62_LABEL_DYNAMIC_ROWS; ++row) {
            s->dynamic_source[bank][row][0] = 0;
            s->dynamic_length[bank][row] = 0;
        }
    z62_labels_pack_dynamic();
    for (z62_u32 language = 0; language < Z62_LABEL_BANKS; ++language) {
        z62_u32 bank = z62_label_bank(language);
        const unsigned short *text = bank == 1 ? z62_cn : bank == 2 ? z62_tw : z62_en;
        z62_u32 *index = s->indices[language] = s->index[language];
        unsigned char *attr = s->attributes[language] = s->attr[language];
        z62_label_copy(index, offsets[language], (Z62_LABEL_STOCK_END + 1u) * sizeof(*index));
        z62_label_copy(attr, attrs[language], Z62_LABEL_STOCK_END);
        for (z62_u32 id = Z62_LABEL_STOCK_END; id < Z62_LABEL_TOTAL_END; ++id)
            attr[id] = attrs[language][Z62_LABEL_TEMPLATE];
        z62_u32 pos = (z62_u32)text - texts[language];
        for (z62_u32 id = Z62_LABEL_STOCK_END + 1u; id < Z62_LABEL_END; ++id) {
            index[id] = pos;
            pos += z62_label_lengths[id - Z62_LABEL_STOCK_END - 1u][bank];
            attr[id] = attrs[language][Z62_LABEL_TEMPLATE];
        }
        index[Z62_LABEL_END] = pos;
    }
    z62_labels_update_dynamic_offsets();
    __asm__ volatile("dmb sy" ::: "memory");
#ifdef Z62_LABEL_FONT
    z62_golden_font_publish(&s->font);
    __asm__ volatile("dmb sy" ::: "memory");
#endif
    roots[1] = (z62_u32)s->style;
    roots[2] = (z62_u32)s->indices;
    roots[3] = (z62_u32)s->attributes;
    __asm__ volatile("dmb sy" ::: "memory");
    z62_labels_ready = 1;
}

static inline __attribute__((unused)) z62_u32 z62_labels_dynamic_id(z62_u32 row)
{
    return row < Z62_LABEL_DYNAMIC_ROWS ? Z62_LABEL_DYNAMIC_FIRST + row : 0u;
}

/* Reserve API for runtime strings.  Each row has independent EN/SC/TC UTF-16
 * buffers; updating a row repacks the three banks and all 36 language offset
 * tables.  Returns 0 on success. */
static __attribute__((unused)) z62_u32 z62_labels_set_dynamic(z62_u32 row,
                                      const unsigned short *en,
                                      const unsigned short *cn,
                                      const unsigned short *tw)
{
    if (!z62_labels_ready || row >= Z62_LABEL_DYNAMIC_ROWS) return 1u;
    struct z62_label_storage *s = &z62_labels;
    const unsigned short *sources[3] = {en, cn, tw};
    for (z62_u32 bank = 0; bank < 3u; ++bank) {
        unsigned short *dst = s->dynamic_source[bank][row];
        z62_u32 length = 0;
        if (sources[bank])
            while (length + 1u < Z62_LABEL_DYNAMIC_UNITS && sources[bank][length]) {
                dst[length] = sources[bank][length];
                ++length;
            }
        dst[length] = 0;
    }
    z62_labels_pack_dynamic();
    z62_labels_update_dynamic_offsets();
    return 0u;
}

static __attribute__((unused)) void z62_labels_clear_dynamic(z62_u32 row)
{
    (void)z62_labels_set_dynamic(row, 0, 0, 0);
}

static __attribute__((unused)) z62_u32 z62_labels_dynamic_style(z62_u32 row, z62_u32 style)
{
    if (!z62_labels_ready || row >= Z62_LABEL_DYNAMIC_ROWS) return 1u;
    z62_labels.style[Z62_LABEL_DYNAMIC_FIRST + row] = (unsigned char)style;
    return 0u;
}

static inline void z62_localize_row(z62_u32 row[7], z62_u32 id)
{
    row[0] = id;
    row[4] &= ~0x200u; /* Drop dynamic ASCII, preserve value/layout flags. */
}
#endif
#endif
