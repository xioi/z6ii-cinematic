/* SPDX-License-Identifier: MIT */
#ifndef Z62_GRID_DIAGONAL_H
#define Z62_GRID_DIAGONAL_H
/* C 1.70 rear LCD frame-guide plane used by og_frame_border_update().
 * Never use the UI/widget plane or a previously cached address as a target. */
#define GRID_FRAME_SLOT 0xc181d3b0u
#define GRID_FRAME_BYTES (GUIDE_LCD_W*GUIDE_LCD_H*4u)
static z62_u32 diagonal_surface,diagonal_video,diagonal_tick;
static unsigned char diagonal_owned[GUIDE_LCD_W/2]; /* 4 quadrants x 2 samples */

static inline void diagonal_clean(volatile z62_u32 *pixel)
{
#ifdef __arm__
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"((z62_u32)pixel&~31u) : "memory");
#else
    (void)pixel;
#endif
}

static inline void diagonal_pixel(volatile z62_u32 *pixel,z62_u32 color,
                                  unsigned char *mask,unsigned bit,int erase)
{
    z62_u32 old=*pixel;
    if(erase) {
        if((*mask&bit) && old==color) {
            *pixel=0;
            diagonal_clean(pixel);
        }
        *mask&=~bit;
    } else if(!old) {
        *pixel=color;
        diagonal_clean(pixel);
        *mask|=bit;
    } else if(old!=color) {
        *mask&=~bit;
    }
}

/* Sample at pixel centers and split opacity between adjacent rows.
 * Mirror one quadrant to keep the four endpoints and the center symmetric. */
static void diagonal_raster(volatile z62_u32 *pixels,unsigned video,int erase)
{
    unsigned height=video ? GUIDE_VIDEO_H : GUIDE_LCD_H;
    unsigned top=video ? GUIDE_VIDEO_Y : 0;
    for(unsigned x=0;x<GUIDE_LCD_W/2;++x) {
        unsigned pos=(2*x+1)*height;
        pos=pos>GUIDE_LCD_W ? pos-GUIDE_LCD_W : 0;
        unsigned y=top+pos/(2*GUIDE_LCD_W);
        unsigned blend=(pos%(2*GUIDE_LCD_W)*192u+GUIDE_LCD_W)/(2*GUIDE_LCD_W);
        if(y==GUIDE_LCD_H/2-1) blend=0;
        for(unsigned i=0;i<2;++i) {
            unsigned alpha=i ? blend : 192u-blend;
            if(!alpha) continue;
            z62_u32 color=(alpha<<24)|0x00d7d7d7u;
            unsigned near=(y+i)*GUIDE_LCD_W,far=(GUIDE_LCD_H-1-y-i)*GUIDE_LCD_W;
            unsigned right=GUIDE_LCD_W-1-x;
            unsigned char *mask=&diagonal_owned[x];
            unsigned bit=1u<<(i*4);
            diagonal_pixel(pixels+near+x,color,mask,bit,erase);
            diagonal_pixel(pixels+near+right,color,mask,bit<<1,erase);
            diagonal_pixel(pixels+far+x,color,mask,bit<<2,erase);
            diagonal_pixel(pixels+far+right,color,mask,bit<<3,erase);
        }
    }
#ifdef __arm__
    __asm__ volatile("dsb sy" ::: "memory");
#endif
}

static void diagonal_update(void)
{
    unsigned video=0;
    int active=selected_style==Z62_GRID_FOUR_X && guide_live_view(&video);
    if(!active && !diagonal_surface) return;
    if(CALL(GUIDE_PENDING,z62_u32,void)()) return;
    const unsigned short *size=CALL(GUIDE_LCD_SIZE,const unsigned short *,z62_u32)(0);
    if(!size || size[0]!=GUIDE_LCD_W || size[1]!=GUIDE_LCD_H) return;
    z62_u32 surface=WORD(GRID_FRAME_SLOT),ui=WORD(GUIDE_DISPLAY_ACTIVE);
    if(!ui || (surface&3u) || surface<0x80000000u || surface>0xe0000000u-GRID_FRAME_BYTES ||
       (surface>ui ? surface-ui : ui-surface)<GRID_FRAME_BYTES) return;
    if(surface!=diagonal_surface && diagonal_surface) {
        for(unsigned i=0;i<sizeof(diagonal_owned);++i) diagonal_owned[i]=0;
        diagonal_surface=0;
    }
    volatile z62_u32 *pixels=(volatile z62_u32 *)surface;
    if(diagonal_surface && (!active || video!=diagonal_video)) {
        diagonal_raster(pixels,diagonal_video,1);
        diagonal_surface=0;
    }
    if(!active) return;
    z62_u32 tick=CALL(GUIDE_TICK,z62_u32,void)();
    if(diagonal_surface && tick-diagonal_tick<GUIDE_INTERVAL) return;
    diagonal_raster(pixels,video,0);
    diagonal_surface=surface;
    diagonal_video=video;
    diagonal_tick=tick;
}
#endif
