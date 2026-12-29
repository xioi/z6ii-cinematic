/* SPDX-License-Identifier: MIT */
#include "z62.h"
#include "plugin.h"
#include "config_schema.h"

#ifndef WORD
#define WORD(a) (*(volatile z62_u32 *)(a))
#define CALL(a, result, ...) ((result (*)(__VA_ARGS__))(a))
#endif

#define HISTOGRAM_DISPLAY_HIST 0u
#define HISTOGRAM_DISPLAY_WAVE 1u
#define HISTOGRAM_DISPLAY_RGB 2u
#define HISTOGRAM_DISPLAY_RAW 3u
#define HISTOGRAM_DISPLAY_RAW_LOG 4u
#define GUI_UPDATE_SLOT Z62_HOOK_LIVE_UPDATE
#define GUI_UPDATE 0x104e9845u
#define HIST_OBJECT_SLOT Z62_HOOK_HIST_OBJECT
#define HIST_STOCK_PAINT 0x105249a5u
#define HIST_BYTE(a) (*(volatile unsigned char *)(a))
#define HIST_ORIGIN 0xc181f8acu
#define HIST_CORNER 0xc181f8b0u
#define HIST_X 475u
#define HIST_Y 269u
#define HIST_XY(x,y) ((x)|((y)<<16))
#define HIST_FULL HIST_XY(675u,370u)
#define HIST_SMALL HIST_XY(477u,271u)

#define WAVE_MAX_COLUMNS 576u
#define WAVE_MAX_LEVELS 288u
#define WAVE_MAX_SAMPLE_ROWS 192u
#define WAVE_RENDER_COLUMNS 192u
#define WAVE_LUMA_SAMPLE_COLUMNS 96u
#define WAVE_LUMA_SAMPLE_ROWS 64u
#define WAVE_RGB_SAMPLE_COLUMNS 96u
#define WAVE_RGB_SAMPLE_ROWS 64u
#define WAVE_RAW_SAMPLE_COLUMNS 96u
#define WAVE_RAW_SAMPLE_ROWS 64u
#define WAVE_CHANNELS 3u
#define WAVE_DISPLAY_LOW 0u
#define WAVE_DISPLAY_HIGH 255u
#define WAVE_RAW_LOW 0u
#define WAVE_RAW_BLACK 252u
#define WAVE_RAW_WHITE 4095u
#define WAVE_PANEL_X HIST_X
#define WAVE_PANEL_Y HIST_Y
#define WAVE_PANEL_WIDTH 200u
#define WAVE_PANEL_HEIGHT 101u

struct wave_range {
    unsigned low,high;
};
struct wave_panel {
    unsigned x,y,w,h;
};
struct wave_map {
    unsigned char pixel[WAVE_MAX_LEVELS*WAVE_MAX_COLUMNS];
};
struct wave_meta {
    unsigned columns,sample_columns,levels,mode;
};

static volatile z62_u32 hist_blank_active, hist_updating, hist_small;
z62_u32 histogram_photo_mode(void);
z62_u32 histogram_video_mode(void);

#define WAVE_ROOT 0xc1d697dcu
#define WAVE_MODE WORD(0xc253dab8u)
static int wave_mode_matches(unsigned session)
{
    return (session&1u) && WAVE_MODE==((session>>1)&1u);
}
static const struct wave_range wave_luma_range={WAVE_DISPLAY_LOW,WAVE_DISPLAY_HIGH};
static const struct wave_range wave_rgb_range={0u,255u};
static const struct wave_range wave_raw_range={WAVE_RAW_BLACK,WAVE_RAW_WHITE};
static struct wave_map wave_maps[2];
static unsigned char wave_render_map[WAVE_MAX_LEVELS*WAVE_RENDER_COLUMNS];
static unsigned wave_render_bank=0xffffffffu, wave_render_tick;
static struct wave_meta wave_meta[2];
static unsigned wave_bank, wave_tick, wave_lock, wave_enabled, wave_generation;
static struct wave_panel wave_drawn_panel;
static unsigned wave_drawn_valid, wave_drawn_tick, wave_drawn_generation;
static unsigned wave_x[WAVE_MAX_COLUMNS];
static unsigned wave_luma_row[WAVE_MAX_SAMPLE_ROWS];
static unsigned wave_chroma_row[WAVE_MAX_SAMPLE_ROWS];
static unsigned short wave_luma_lut[256];
static unsigned short wave_rgb_lut[256];
static unsigned short wave_raw_lut[4096];
static unsigned short wave_raw_log_lut[4096];
static unsigned wave_lut_levels;
static z62_u32 hist_object(void);

#ifdef Z62_WAVE_DIAG
static unsigned wave_diag_stage, wave_diag_worker_early;
static unsigned wave_diag_gui, wave_diag_paint, wave_diag_target;
static unsigned wave_diag_draw_ok, wave_diag_draw_fail, wave_diag_stock;
static unsigned wave_diag_worker, wave_diag_sample_ok, wave_diag_sample_fail;
static unsigned wave_diag_next, wave_diag_write_tick;
static unsigned wave_diag_frame[12];
struct wave_diag_report {
    z62_u32 magic,version,bytes,tick;
    z62_u32 gui,paint,target,draw_ok,draw_fail,stock;
    z62_u32 worker,sample_ok,sample_fail,sample_stage,worker_early;
    z62_u32 enabled,generation,bank,wave_tick,lock,blank;
    z62_u32 photo_mode,video_mode,wave_mode,page,last_page,scene,lcd,layout;
    z62_u32 obj,obj28,obj4c,output;
    z62_u32 frame[12];
    z62_u32 write_result,close_result,volume,file_index;
};
static struct wave_diag_report wave_diag_report;

static z62_u32 wave_diag_exists(const char *path)
{
    z62_u32 file[10];
    for(unsigned i=0;i<10u;++i) file[i]=0;
    CALL(0x104d67a5u,void,z62_u32 *,const char *)(file,path);
    z62_u32 result=CALL(0x104d67a9u,z62_u32,z62_u32 *,z62_u32,z62_u32)(file,0,0);
    if(result!=0x043a0080u) return 0;
    CALL(0x104d6835u,z62_u32,z62_u32 *)(file);
    return 1;
}

static z62_u32 wave_diag_write(int file,const void *buffer,z62_u32 size)
{
    z62_u32 actual=0;
    struct { z62_u32 kind; const void *buffer; z62_u32 capacity; } request={1,buffer,size};
    CALL(0x1034bdadu,void,void *,z62_u32)((void *)buffer,size);
    z62_u32 result=CALL(0x105c17e5u,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,size,&actual);
    return result ? result : actual!=size;
}

static void wave_diag_tick(void)
{
    z62_u32 now=CALL(0x106317d5u,z62_u32,void)();
    if(!now || (wave_diag_write_tick && now-wave_diag_write_tick<5000u)) return;
    wave_diag_write_tick=now;
    struct wave_diag_report *r=&wave_diag_report;
    for(unsigned i=0;i<sizeof(*r)/4u;++i) ((z62_u32 *)r)[i]=0;
    r->magic=0x31445657u; r->version=1; r->bytes=sizeof(*r); r->tick=now;
    r->gui=wave_diag_gui; r->paint=wave_diag_paint; r->target=wave_diag_target;
    r->draw_ok=wave_diag_draw_ok; r->draw_fail=wave_diag_draw_fail; r->stock=wave_diag_stock;
    r->worker=wave_diag_worker; r->sample_ok=wave_diag_sample_ok;
    r->sample_fail=wave_diag_sample_fail; r->sample_stage=wave_diag_stage;
    r->worker_early=wave_diag_worker_early; r->enabled=wave_enabled;
    r->generation=wave_generation; r->bank=wave_bank; r->wave_tick=wave_tick;
    r->lock=wave_lock; r->blank=hist_blank_active;
    r->photo_mode=histogram_photo_mode(); r->video_mode=histogram_video_mode();
    r->wave_mode=WAVE_MODE; r->page=HIST_BYTE(0xc202bf40u+0x19e);
    r->last_page=HIST_BYTE(0xc202c2c4u+0x19e); r->scene=HIST_BYTE(0xc181dabdu);
    r->lcd=WORD(0xc181d3ccu); r->layout=CALL(0x10623dadu,z62_u32,void)();
    r->obj=hist_object(); r->obj28=r->obj ? WORD(r->obj+0x28u) : 0;
    r->obj4c=r->obj ? WORD(r->obj+0x4cu) : 0; r->output=WORD(0xc181d3acu);
    for(unsigned i=0;i<12u;++i) r->frame[i]=wave_diag_frame[i];
    char path[16]={'B',':','\\','W','V','D','0','0','0','.','B','I','N',0,0,0};
    for(unsigned attempt=0;attempt<1000u;++attempt,++wave_diag_next) {
        unsigned index=wave_diag_next%1000u;
        path[6]=(char)('0'+index/100u); path[7]=(char)('0'+index/10u%10u);
        path[8]=(char)('0'+index%10u);
        int file=-1;
        for(unsigned volume=0;volume<2u && file<0;++volume) {
            path[0]=(char)(volume ? 'A' : 'B');
            if(wave_diag_exists(path)) continue;
            file=CALL(0x105c1897u,int,const char *,z62_u32)(path,0);
            if(file>=0) r->volume=volume ? 'A' : 'B';
        }
        if(file<0) continue;
        r->file_index=index;
        r->write_result=wave_diag_write(file,r,sizeof(*r));
        r->close_result=CALL(0x105c1749u,z62_u32,int)(file);
        ++wave_diag_next;
        return;
    }
}
#endif

static unsigned wave_plot_columns(const struct wave_panel *panel)
{
    unsigned columns=panel->w>8u ? panel->w-8u : 1u;
    return columns>WAVE_MAX_COLUMNS ? WAVE_MAX_COLUMNS : columns;
}

static unsigned wave_plot_levels(const struct wave_panel *panel)
{
    unsigned levels=panel->h>5u ? panel->h-5u : 1u;
    return levels>WAVE_MAX_LEVELS ? WAVE_MAX_LEVELS : levels;
}

static struct wave_panel wave_panel_current(void);

static unsigned wave_coord(unsigned index,unsigned count,unsigned extent)
{
    unsigned numerator=(2u*index+1u)*extent;
    if(count==192u) return numerator/384u;
    if(count==384u) return numerator/768u;
    if(count==576u) return numerator/1152u;
    if(count==144u) return numerator/288u;
    if(count==128u) return numerator/256u;
    if(count==120u) return numerator/240u;
    if(count==96u) return numerator/192u;
    if(count==80u) return numerator/160u;
    if(count==64u) return numerator/128u;
    if(count==40u) return numerator/80u;
    if(count==32u) return numerator/64u;
    if(count==20u) return numerator/40u;
    return numerator>>9;
}

static int wave_span(unsigned address,unsigned bytes)
{
    if (address<0x40000000u || !bytes || address>0xffffffffu-bytes) return 0;
    for (unsigned i=address>>20;i<=((address+bytes-1)>>20);++i) {
        unsigned entry=WORD(0x10030000u+4*i)^(i<<20);
        if (entry!=0x14422u && entry!=0x14426u) return 0;
    }
    return 1;
}

static int wave_stable(unsigned holder,unsigned frame,const unsigned *snapshot,unsigned callback)
{
    __asm__ volatile("dmb sy" ::: "memory");
    for (unsigned i=0;i<8;++i) if (WORD(frame+4*i)!=snapshot[i]) return 0;
    return WORD(frame+0x84)==callback && WORD(holder)==frame;
}

static unsigned wave_level(unsigned value,const struct wave_range *range,unsigned levels)
{
    if(value<=range->low) return 0u;
    if(value>=range->high) return levels-1u;
    return (value-range->low)*(levels-1u)/(range->high-range->low);
}

static unsigned wave_raw_log_level(unsigned value,unsigned levels)
{
    if(value<=256u) return 0;
    if(value>=4095u) return levels-1u;
    unsigned log=31u-(unsigned)__builtin_clz(value);
    unsigned mantissa=value-(1u<<log);
    unsigned level=levels*(log-8u)/4u + levels*mantissa/(4u*(1u<<log));
    return level>=levels ? levels-1u : level;
}

static void wave_luts_update(unsigned levels)
{
    if(levels==wave_lut_levels) return;
    for(unsigned v=0;v<256u;++v) {
        wave_luma_lut[v]=(unsigned short)wave_level(v,&wave_luma_range,levels);
        wave_rgb_lut[v]=(unsigned short)wave_level(v,&wave_rgb_range,levels);
    }
    for(unsigned v=0;v<4096u;++v) {
        wave_raw_lut[v]=(unsigned short)wave_level(v,&wave_raw_range,levels);
        wave_raw_log_lut[v]=(unsigned short)wave_raw_log_level(v,levels);
    }
    wave_lut_levels=levels;
}

static unsigned wave_clip(int value)
{
    return value<0 ? 0u : value>255 ? 255u : (unsigned)value;
}

static const struct wave_panel wave_panel_fixed={
    WAVE_PANEL_X,WAVE_PANEL_Y,WAVE_PANEL_WIDTH,WAVE_PANEL_HEIGHT
};

#if Z62_RAW12_VIDEO && Z62_WITH_RAW12_HOOK_ONLY && Z62_RAW12_VIDEO_PREVIEW_RING
static int wave_raw_sample(unsigned char *out,unsigned columns,unsigned levels,unsigned log_mode)
{
    if(!__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) return 0;
    if(RH_BYTE(RH_MOVIE_ACTIVE)!=1u) return 0;
    if(!rv_frame_bytes || !rv_input_pitch || !rv_width || !rv_height ||
       !raw12_single_width || !raw12_single_height) return 0;
    if(rv_crop_x+rv_width>raw12_single_width || rv_crop_y+rv_height>raw12_single_height) return 0;
    struct rv_frontend_snapshot before,after;
    rv_frontend_read(&before);
    if(!rv_preview_geometry(&before)) return 0;
    z62_u32 source=rv_preview_slots[(before.index+3u)&3u];
    if(!raw12_single_ram(source,rv_frame_bytes)) return 0;
    z62_u32 frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE);
    if(!frame) return 0;
    unsigned row_bytes=(rv_width*12u)/8u;
    unsigned crop_byte_x=(rv_crop_x*12u)/8u;
    const unsigned short *lut=log_mode ? wave_raw_log_lut : wave_raw_lut;
    for(unsigned i=0;i<levels*columns;++i) out[i]=0;
    for(unsigned row=0;row<WAVE_RAW_SAMPLE_ROWS;++row) {
        unsigned sy=rv_crop_y+wave_coord(row,WAVE_RAW_SAMPLE_ROWS,rv_height);
        unsigned line=source+sy*rv_input_pitch;
        RH_CALL(0x1034bde9u,void,void *,z62_u32)((unsigned char *)(line+crop_byte_x),row_bytes);
        for(unsigned x=0;x<columns;++x) {
            unsigned sx=rv_crop_x+wave_coord(x,columns,rv_width);
            unsigned base=line+((sx>>1)*3u);
            unsigned value;
            if(sx&1u)
                value=(unsigned)((HIST_BYTE(base+1u)>>4)|(HIST_BYTE(base+2u)<<4));
            else
                value=(unsigned)(HIST_BYTE(base)|((HIST_BYTE(base+1u)&0x0fu)<<8));
            unsigned level=lut[value];
            unsigned char *p=&out[level*columns+x];
            unsigned count=*p&3u;
            if(count<3u) *p=(unsigned char)(count+1u);
        }
    }
    rv_frontend_read(&after);
    z62_u32 end_frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE);
    if(!__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE) ||
       end_frame-frame>2u || !rv_preview_matches_within(&after,&before,2u)) return 0;
    return 1;
}
#endif

static int wave_sample(unsigned mode,unsigned target,struct wave_meta *meta)
{
    struct wave_panel panel=wave_panel_current();
    unsigned columns=wave_plot_columns(&panel);
    unsigned levels=wave_plot_levels(&panel);
    unsigned requested=mode;
    meta->columns=columns;
    meta->levels=levels;
    meta->mode=requested;
    meta->sample_columns=columns;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=1;
#endif
    wave_luts_update(levels);
    unsigned char *out=wave_maps[target].pixel;
    if(mode>=HISTOGRAM_DISPLAY_RAW) {
#if Z62_RAW12_VIDEO && Z62_WITH_RAW12_HOOK_ONLY && Z62_RAW12_VIDEO_PREVIEW_RING
        if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE) && RH_BYTE(RH_MOVIE_ACTIVE)==1u) {
            meta->sample_columns=columns<WAVE_RAW_SAMPLE_COLUMNS ? columns : WAVE_RAW_SAMPLE_COLUMNS;
            return wave_raw_sample(out,meta->sample_columns,levels,mode==HISTOGRAM_DISPLAY_RAW_LOG);
        }
#endif
        mode=HISTOGRAM_DISPLAY_WAVE;
    }
    int rgb=mode==HISTOGRAM_DISPLAY_RGB;
    unsigned sample_columns=rgb ? WAVE_RGB_SAMPLE_COLUMNS : columns;
    unsigned sample_rows=rgb ? WAVE_RGB_SAMPLE_ROWS : WAVE_LUMA_SAMPLE_ROWS;
    if(sample_columns>columns) sample_columns=columns;
    if(sample_rows>WAVE_MAX_SAMPLE_ROWS) sample_rows=WAVE_MAX_SAMPLE_ROWS;
    meta->sample_columns=sample_columns;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=10;
#endif
    unsigned holder=WAVE_ROOT+0x714, frame=WORD(holder);
    if (!frame) {
        holder=WAVE_ROOT+0x718;
        frame=WORD(holder);
    }
    if (!frame) return 0;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=11;
#endif
    unsigned offset=frame-(WAVE_ROOT+0xf8);
    if (offset>=8*0x88 || offset%0x88) return 0;
    unsigned s[8];
    for (unsigned i=0;i<8;++i) s[i]=WORD(frame+4*i);
    unsigned callback=WORD(frame+0x84);
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=12;
    wave_diag_frame[0]=holder; wave_diag_frame[1]=frame;
    for(unsigned i=0;i<8u;++i) wave_diag_frame[2u+i]=s[i];
    wave_diag_frame[10]=callback; wave_diag_frame[11]=frame+0x84u;
#endif
    if (s[0]!=1 || (s[1]&65535)!=2 || !(callback&1) || callback<0x10020000u || callback>=0x12000000u) return 0;
    unsigned pitch=s[1]>>16,frame_rows=s[3]&65535,width=s[3]>>16,height=s[4]&65535;
    unsigned left=s[4]>>16,top=s[5]&65535,y=s[6],uv=s[7];
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=13;
#endif
    if (!width || !height || pitch>4096 || frame_rows>4096 ||
        left+width>(s[2]>>16) || left+width>pitch || top+height>frame_rows ||
        uv<=y || uv-y<pitch*frame_rows) return 0;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=14;
#endif
    if (!wave_span(y,pitch*frame_rows)) return 0;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=15;
#endif
    if (rgb && ((pitch&1u) || (frame_rows&1u) || !wave_span(uv,(pitch*frame_rows)/2u))) return 0;
    for (unsigned x=0;x<sample_columns;++x)
        wave_x[x]=left+wave_coord(x,sample_columns,width);
    for (unsigned row=0;row<sample_rows;++row) {
        unsigned sy=top+wave_coord(row,sample_rows,height);
        wave_luma_row[row]=sy*pitch;
        wave_chroma_row[row]=(sy>>1)*pitch;
    }
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=20;
#endif
    if (!wave_stable(holder,frame,s,callback)) return 0;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=30;
#endif
    for (unsigned i=0;i<levels*sample_columns;++i) out[i]=0;
    for (unsigned row=0;row<sample_rows;++row) {
        if ((row&15u)==0u && WORD(holder)!=frame) return 0;
        unsigned luma_base=y+wave_luma_row[row];
        if (rgb) {
            unsigned chroma_base=uv+wave_chroma_row[row];
            for (unsigned x=0;x<sample_columns;++x) {
                unsigned sx=wave_x[x], sx2=sx&~1u;
                int yv=HIST_BYTE(luma_base+sx);
                unsigned chroma=chroma_base+sx2;
                int u=HIST_BYTE(chroma)-128, v=HIST_BYTE(chroma+1u)-128;
                unsigned rv=(unsigned)wave_clip((256*yv+359*v+128)>>8);
                unsigned gv=(unsigned)wave_clip((256*yv-88*u-183*v+128)>>8);
                unsigned bv=(unsigned)wave_clip((256*yv+454*u+128)>>8);
                unsigned lr=wave_rgb_lut[rv],lg=wave_rgb_lut[gv],lb=wave_rgb_lut[bv];
                unsigned char *pr=&out[lr*sample_columns+x];
                if((*pr&3u)<3u) *pr=(unsigned char)(*pr+1u);
                unsigned char *pg=&out[lg*sample_columns+x];
                if(((*pg>>2)&3u)<3u) *pg=(unsigned char)(*pg+4u);
                unsigned char *pb=&out[lb*sample_columns+x];
                if(((*pb>>4)&3u)<3u) *pb=(unsigned char)(*pb+16u);
            }
        } else {
            for (unsigned x=0;x<sample_columns;++x) {
                unsigned yv=HIST_BYTE(luma_base+wave_x[x]);
                unsigned level=wave_luma_lut[yv];
                unsigned char *p=&out[level*sample_columns+x];
                if((*p&3u)<3u) *p=(unsigned char)(*p+1u);
            }
        }
    }
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=40;
#endif
    if (!wave_stable(holder,frame,s,callback)) return 0;
#ifdef Z62_WAVE_DIAG
    wave_diag_stage=100;
#endif
    return 1;
}

static int hist_lcd_page(void);

z62_u32 histogram_sample_worker(void)
{
#ifdef Z62_WAVE_RECORD_PAUSE
    if(HIST_BYTE(0xc18117a8u)==1u) return 100;
#endif
    unsigned shooting=WAVE_MODE;
    unsigned display=shooting==0u ? histogram_photo_mode() :
                     shooting==1u ? histogram_video_mode() : HISTOGRAM_DISPLAY_HIST;
#ifdef Z62_WAVE_DIAG
    ++wave_diag_worker;
    wave_diag_worker_early=0;
    wave_diag_tick();
#endif
    unsigned session=__atomic_load_n(&wave_enabled,__ATOMIC_ACQUIRE);
    if (!wave_mode_matches(session) || !hist_lcd_page()) {
#ifdef Z62_WAVE_DIAG
        wave_diag_worker_early=1;
#endif
        return 50;
    }
    unsigned now=CALL(0x106317d5u,z62_u32,void)();
    if (!now) {
#ifdef Z62_WAVE_DIAG
        wave_diag_worker_early=2;
#endif
        return 10;
    }
    if (session==wave_generation && wave_tick && now-wave_tick<100) {
#ifdef Z62_WAVE_DIAG
        wave_diag_worker_early=3;
#endif
        return 100-(now-wave_tick);
    }
    unsigned target=wave_bank^1u;
    struct wave_meta sampled;
    int sampled_ok=wave_sample(display,target,&sampled);
#ifdef Z62_WAVE_DIAG
    if(sampled_ok) ++wave_diag_sample_ok;
    else {
        ++wave_diag_sample_fail;
        wave_diag_worker_early=4;
    }
#endif
    if (!sampled_ok) return 20;
    if (__atomic_exchange_n(&wave_lock,1,__ATOMIC_ACQUIRE)) {
#ifdef Z62_WAVE_DIAG
        wave_diag_worker_early=5;
#endif
        return 5;
    }
    if (__atomic_load_n(&wave_enabled,__ATOMIC_ACQUIRE)==session && wave_mode_matches(session) &&
        hist_lcd_page()) {
        wave_meta[target]=sampled;
        wave_bank=target;
        wave_generation=session;
        wave_tick=now;
    }
    __atomic_store_n(&wave_lock,0,__ATOMIC_RELEASE);
    return 100;
}

z62_u32 histogram_photo_mode(void)
{
    return z62_cfg_get_hist_photo();
}

z62_u32 histogram_video_mode(void)
{
    return z62_cfg_get_hist_video();
}

z62_u32 histogram_set_photo_mode(z62_u32 mode)
{
    if(mode>HISTOGRAM_DISPLAY_RGB) return 1u;
    return z62_cfg_set_hist_photo(mode)==Z62_USER_CONFIG_OK ? 0u : 1u;
}

z62_u32 histogram_set_video_mode(z62_u32 mode)
{
    if(mode>HISTOGRAM_DISPLAY_RAW_LOG) return 1u;
    return z62_cfg_set_hist_video(mode)==Z62_USER_CONFIG_OK ? 0u : 1u;
}

static int hist_lcd_page(void)
{
    return WAVE_MODE<=1u && HIST_BYTE(0xc181dabdu)==0 &&
           (WORD(0xc181d3ccu)&1u) && HIST_BYTE(0xc202bf40u+0x19e)==2 &&
           HIST_BYTE(0xc202c2c4u+0x19e)==2;
}

static void wave_tile(unsigned x,unsigned y,unsigned w,unsigned h,z62_u32 ink)
{
    _Alignas(4) unsigned short rect[4]={x,y,w,h};
    CALL(0x10524929u,void,const unsigned short *,z62_u32)(rect,ink);
}

static void wave_panel_tile(const struct wave_panel *panel,unsigned x,unsigned y,
                            unsigned w,unsigned h,z62_u32 ink)
{
    wave_tile(panel->x+x,panel->y+y,w,h,ink);
}

static const unsigned short wave_luma_palette[4]={0u,0x2d9u,0x2d7u,1u};
static const unsigned short wave_rgb_palette[64]={
    0x000u,0x320u,0x321u,0x002u,0x33au,0x225u,0x259u,0x359u,
    0x23du,0x240u,0x21au,0x055u,0x004u,0x1dau,0x239u,0x008u,
    0x23au,0x29au,0x23cu,0x02cu,0x13bu,0x0a7u,0x2c3u,0x026u,
    0x028u,0x2c5u,0x1beu,0x14bu,0x2dfu,0x286u,0x283u,0x0afu,
    0x23au,0x23cu,0x23cu,0x236u,0x085u,0x2c2u,0x2c8u,0x059u,
    0x2b5u,0x100u,0x00fu,0x065u,0x2dfu,0x286u,0x289u,0x192u,
    0x005u,0x234u,0x291u,0x007u,0x02au,0x05du,0x290u,0x236u,
    0x051u,0x05du,0x28cu,0x05eu,0x006u,0x2b3u,0x05cu,0x001u
};

static const z62_u32 wave_luma_stored[4]={
    0xff000000u,0xffa0a0a0u,0xffd8d8d8u,0xffffffffu
};
static const z62_u32 wave_rgb_stored[64]={
    0xff000000u,0xff0a0a64u,0xff0000a0u,0xff0000ffu,0xff003f00u,0xff085464u,0xff0054a9u,0xff0155ffu,
    0xff09800du,0xff11827fu,0xff008caau,0xff009cffu,0xff00ff00u,0xff24ff43u,0xff0aebe6u,0xff00ffffu,
    0xff7f0e11u,0xff601850u,0xff871083u,0xff2900f7u,0xff524514u,0xff5a5a5au,0xff5665b7u,0xff6464ffu,
    0xff52c001u,0xff539262u,0xff4f92b6u,0xff5291f1u,0xff68e600u,0xff7eeb79u,0xff69e69eu,0xff64f2ffu,
    0xff7f0e11u,0xff871083u,0xff871083u,0xffec0ff3u,0xff944500u,0xffb06f6cu,0xffa96993u,0xff7871fcu,
    0xffb4b200u,0xff989d6cu,0xffa0a0a0u,0xff9c9cffu,0xff68e600u,0xff7eeb79u,0xff94fca0u,0xffabfaffu,
    0xffff0000u,0xffee0d12u,0xfffc00c4u,0xffff00ffu,0xfff86e00u,0xffff7734u,0xfff860a0u,0xffec0ff3u,
    0xffffae00u,0xffff7734u,0xfff890b8u,0xfffac2deu,0xffffff00u,0xfff8f882u,0xfffdf8b2u,0xffffffffu
};

static struct wave_panel wave_panel_current(void)
{
    return wave_panel_fixed;
}

static void wave_vertical_fill(unsigned char *map,unsigned levels,unsigned columns,
                                unsigned channels,unsigned max_gap)
{
    for(unsigned x=0;x<columns;++x) {
        for(unsigned ch=0;ch<channels;++ch) {
            unsigned shift=ch*2u;
            int last=-1;
            for(unsigned level=0;level<levels;++level) {
                unsigned char *p=&map[level*columns+x];
                unsigned count=((unsigned)*p>>shift)&3u;
                if(!count) continue;
                if(last>=0 && level-(unsigned)last>1u &&
                   level-(unsigned)last-1u<=max_gap) {
                    for(int gap=last+1;gap<(int)level;++gap) {
                        unsigned char *q=&map[(unsigned)gap*columns+x];
                        if((((unsigned)*q>>shift)&3u)==0)
                            *q=(unsigned char)(*q|(1u<<shift));
                    }
                }
                last=(int)level;
            }
        }
    }
}

static const unsigned char wave_aa_alpha[256]={
    128u,128u,129u,129u,130u,130u,131u,131u,132u,132u,133u,133u,134u,134u,135u,135u,
    136u,136u,137u,137u,138u,138u,139u,139u,140u,140u,141u,141u,142u,142u,143u,143u,
    144u,144u,145u,145u,146u,146u,147u,147u,148u,148u,149u,149u,150u,150u,151u,151u,
    152u,152u,153u,153u,154u,154u,155u,155u,156u,156u,157u,157u,158u,158u,159u,159u,
    160u,160u,161u,161u,162u,162u,163u,163u,164u,164u,165u,165u,166u,166u,167u,167u,
    168u,168u,169u,169u,170u,170u,171u,171u,172u,172u,173u,173u,174u,174u,175u,175u,
    176u,176u,177u,177u,178u,178u,179u,179u,180u,180u,181u,181u,182u,182u,183u,183u,
    184u,184u,185u,185u,186u,186u,187u,187u,188u,188u,189u,189u,190u,190u,191u,191u,
    192u,192u,193u,193u,194u,194u,195u,195u,196u,196u,197u,197u,198u,198u,199u,199u,
    200u,200u,201u,201u,202u,202u,203u,203u,204u,204u,205u,205u,206u,206u,207u,207u,
    208u,208u,209u,209u,210u,210u,211u,211u,212u,212u,213u,213u,214u,214u,215u,215u,
    216u,216u,217u,217u,218u,218u,219u,219u,220u,220u,221u,221u,222u,222u,223u,223u,
    224u,224u,225u,225u,226u,226u,227u,227u,228u,228u,229u,229u,230u,230u,231u,231u,
    232u,232u,233u,233u,234u,234u,235u,235u,236u,236u,237u,237u,238u,238u,239u,239u,
    240u,240u,241u,241u,242u,242u,243u,243u,244u,244u,245u,245u,246u,246u,247u,247u,
    248u,248u,249u,249u,250u,250u,251u,251u,252u,252u,253u,253u,254u,254u,255u,255u,
};

static const unsigned int wave_aa_scale[256]={
    130560u,130560u,129548u,129548u,128551u,128551u,127570u,127570u,
    126604u,126604u,125652u,125652u,124714u,124714u,123790u,123790u,
    122880u,122880u,121983u,121983u,121099u,121099u,120228u,120228u,
    119369u,119369u,118523u,118523u,117688u,117688u,116865u,116865u,
    116053u,116053u,115253u,115253u,114464u,114464u,113685u,113685u,
    112917u,112917u,112159u,112159u,111411u,111411u,110673u,110673u,
    109945u,109945u,109227u,109227u,108517u,108517u,107817u,107817u,
    107126u,107126u,106444u,106444u,105770u,105770u,105105u,105105u,
    104448u,104448u,103799u,103799u,103159u,103159u,102526u,102526u,
    101900u,101900u,101283u,101283u,100673u,100673u,100070u,100070u,
    99474u,99474u,98886u,98886u,98304u,98304u,97729u,97729u,
    97161u,97161u,96599u,96599u,96044u,96044u,95495u,95495u,
    94953u,94953u,94416u,94416u,93886u,93886u,93361u,93361u,
    92843u,92843u,92330u,92330u,91822u,91822u,91321u,91321u,
    90824u,90824u,90333u,90333u,89848u,89848u,89367u,89367u,
    88892u,88892u,88422u,88422u,87956u,87956u,87496u,87496u,
    87040u,87040u,86589u,86589u,86143u,86143u,85701u,85701u,
    85264u,85264u,84831u,84831u,84402u,84402u,83978u,83978u,
    83558u,83558u,83143u,83143u,82731u,82731u,82324u,82324u,
    81920u,81920u,81520u,81520u,81125u,81125u,80733u,80733u,
    80345u,80345u,79960u,79960u,79579u,79579u,79202u,79202u,
    78829u,78829u,78459u,78459u,78092u,78092u,77729u,77729u,
    77369u,77369u,77012u,77012u,76659u,76659u,76309u,76309u,
    75962u,75962u,75618u,75618u,75278u,75278u,74940u,74940u,
    74606u,74606u,74274u,74274u,73945u,73945u,73620u,73620u,
    73297u,73297u,72977u,72977u,72659u,72659u,72345u,72345u,
    72033u,72033u,71724u,71724u,71417u,71417u,71114u,71114u,
    70812u,70812u,70513u,70513u,70217u,70217u,69923u,69923u,
    69632u,69632u,69343u,69343u,69057u,69057u,68772u,68772u,
    68490u,68490u,68211u,68211u,67934u,67934u,67659u,67659u,
    67386u,67386u,67115u,67115u,66847u,66847u,66580u,66580u,
    66316u,66316u,66054u,66054u,65794u,65794u,65536u,65536u,
};

static unsigned wave_interp_weight(unsigned k,unsigned j)
{
    if(k<=1u) return 0u;
    return j+1u==k ? 2u : 0u;
}

static unsigned wave_interp_code(unsigned a,unsigned b,unsigned w)
{
    if(!w || a==b) return a;
    unsigned r=(((a&3u)*(8u-w)+(b&3u)*w+7u)>>3)&3u;
    unsigned g=((((a>>2)&3u)*(8u-w)+((b>>2)&3u)*w+7u)>>3)&3u;
    unsigned bl=((((a>>4)&3u)*(8u-w)+((b>>4)&3u)*w+7u)>>3)&3u;
    return r|(g<<2)|(bl<<4);
}

static const unsigned char wave_dens[193]={
    0u,2u,4u,6u,10u,12u,14u,18u,20u,22u,25u,27u,29u,33u,35u,37u,
    40u,42u,44u,48u,49u,51u,55u,56u,58u,62u,63u,65u,69u,70u,72u,75u,
    77u,79u,82u,84u,85u,89u,90u,92u,95u,97u,98u,101u,103u,104u,107u,109u,
    110u,113u,115u,116u,119u,121u,122u,125u,127u,128u,131u,132u,134u,136u,138u,139u,
    142u,143u,144u,146u,148u,150u,151u,153u,155u,156u,158u,160u,161u,163u,164u,166u,
    168u,169u,170u,173u,174u,175u,177u,178u,179u,181u,182u,184u,186u,187u,188u,190u,
    191u,192u,194u,195u,196u,198u,199u,199u,201u,202u,203u,205u,206u,207u,208u,209u,
    210u,212u,213u,213u,215u,216u,217u,218u,219u,220u,221u,222u,223u,224u,225u,225u,
    227u,227u,228u,229u,230u,231u,231u,232u,233u,234u,235u,235u,236u,237u,237u,238u,
    239u,239u,240u,241u,241u,242u,243u,243u,244u,244u,245u,245u,246u,246u,247u,247u,
    248u,248u,249u,249u,249u,250u,250u,250u,251u,251u,251u,252u,252u,252u,253u,253u,
    253u,253u,254u,254u,254u,254u,254u,254u,255u,255u,255u,255u,255u,255u,255u,255u,
    255u,
};

static void wave_draw_panel(const struct wave_panel *panel,const struct wave_meta *meta,
                            const struct wave_map *map,unsigned bank,unsigned tick)
{
    if(panel->w<8u || panel->h<8u) return;
    wave_panel_tile(panel,0u,0u,panel->w,panel->h,0x2d9);
    wave_panel_tile(panel,1u,1u,panel->w-2u,panel->h-2u,0x2f4);
    unsigned columns=meta->columns, levels=meta->levels, sample_columns=meta->sample_columns;
    if(!columns || !levels || !sample_columns || columns>WAVE_MAX_COLUMNS || levels>WAVE_MAX_LEVELS) return;
    if(sample_columns>columns) sample_columns=columns;
    unsigned k=0,rem=columns;
    while(rem>=sample_columns) { rem-=sample_columns; ++k; }
    if(rem || !k || k>6u) return;
    if(panel->w<columns+2u || panel->h<levels+2u) return;
    unsigned offset_x=(panel->w-columns)/2u;
    unsigned offset_y=(panel->h-levels)/2u;
    for(unsigned i=1u;i<4u;++i) {
        unsigned y=offset_y+levels*i/4u;
        wave_panel_tile(panel,1u,y,panel->w-2u,1u,0x2da);
    }
    int rgb=meta->mode==HISTOGRAM_DISPLAY_RGB;
    const unsigned char *pixels=map->pixel;
    if(sample_columns<=WAVE_RENDER_COLUMNS && levels*sample_columns<=sizeof(wave_render_map)) {
        if(wave_render_bank!=bank || wave_render_tick!=tick) {
            unsigned bytes=levels*sample_columns;
            for(unsigned i=0;i<bytes;++i) wave_render_map[i]=pixels[i];
            unsigned channels=rgb ? 3u : 1u;
            unsigned max_gap=rgb ? (levels>=288u?2u:1u) : (levels>=192u?2u:1u);
            wave_vertical_fill(wave_render_map,levels,sample_columns,channels,max_gap);
            wave_render_bank=bank;
            wave_render_tick=tick;
        }
        pixels=wave_render_map;
    }
    z62_u32 *fb=0;
    if(HIST_BYTE(0xc181dabd)==0u && WORD(0xc181d3acu)) {
        const unsigned short *size=CALL(0x1063839bu,const unsigned short *,z62_u32)(0);
        if(size && size[0]==720u && size[1]==480u)
            fb=(z62_u32 *)(unsigned long)CALL(0x103c81a7u,z62_u32,z62_u32)(WORD(0xc181d3a8u+4u));
    }
    unsigned base_x=panel->x+offset_x;
    if(fb) {
        for(unsigned level=0;level<levels;++level) {
            unsigned py=panel->y+offset_y+(levels-1u-level);
            z62_u32 *dst=fb+py*720u+base_x;
            const unsigned char *rowc=pixels+level*sample_columns;
            const unsigned char *rowu=level+1u<levels ? pixels+(level+1u)*sample_columns : rowc;
            const unsigned char *rowd=level ? pixels+(level-1u)*sample_columns : rowc;
            unsigned dx=0;
            for(unsigned i=0;i<sample_columns;++i) {
                unsigned next=(i+1u<sample_columns) ? i+1u : i;
                unsigned va0=6u*(rowc[i]&3u)+(rowu[i]&3u)+(rowd[i]&3u);
                unsigned vb0=6u*(rowc[next]&3u)+(rowu[next]&3u)+(rowd[next]&3u);
                unsigned va1=0,va2=0,vb1=0,vb2=0;
                if(rgb) {
                    va1=6u*((rowc[i]>>2)&3u)+((rowu[i]>>2)&3u)+((rowd[i]>>2)&3u);
                    vb1=6u*((rowc[next]>>2)&3u)+((rowu[next]>>2)&3u)+((rowd[next]>>2)&3u);
                    va2=6u*((rowc[i]>>4)&3u)+((rowu[i]>>4)&3u)+((rowd[i]>>4)&3u);
                    vb2=6u*((rowc[next]>>4)&3u)+((rowu[next]>>4)&3u)+((rowd[next]>>4)&3u);
                }
                if(!va0 && !vb0 && !va1 && !vb1 && !va2 && !vb2) {
                    dx+=k;
                    continue;
                }
                for(unsigned j=0;j<k;++j,++dx) {
                    unsigned w=k==1u ? 0u : wave_interp_weight(k,j);
                    unsigned d0=wave_dens[va0*(8u-w)+vb0*w];
                    unsigned mx=d0;
                    unsigned d1=0,d2=0;
                    if(rgb) {
                        d1=wave_dens[va1*(8u-w)+vb1*w];
                        d2=wave_dens[va2*(8u-w)+vb2*w];
                        if(d1>mx) mx=d1;
                        if(d2>mx) mx=d2;
                    } else if(!d0) continue;
                    if(!mx) continue;
                    unsigned scale=wave_aa_scale[mx];
                    unsigned sa=wave_aa_alpha[mx];
                    unsigned sr=rgb ? (d0*scale+32768u)>>16 : (d0*scale+32768u)>>16;
                    unsigned sg=rgb ? (d1*scale+32768u)>>16 : sr;
                    unsigned sb=rgb ? (d2*scale+32768u)>>16 : sr;
                    if(sr>255u) sr=255u;
                    if(sg>255u) sg=255u;
                    if(sb>255u) sb=255u;
                    dst[dx]=sr|(sg<<8)|(sb<<16)|(sa<<24);
                }
            }
        }
    } else {
        for(unsigned level=0;level<levels;++level) {
            unsigned py=panel->y+offset_y+(levels-1u-level);
            const unsigned char *row=pixels+level*sample_columns;
            unsigned run_start=0,run_code=0,dx=0;
            for(unsigned i=0;i<sample_columns;++i) {
                unsigned a=row[i], b=(i+1u<sample_columns) ? row[i+1u] : a;
                for(unsigned j=0;j<k;++j,++dx) {
                    unsigned code=k==1u ? a : wave_interp_code(a,b,wave_interp_weight(k,j));
                    if(rgb ? code>=64u : code>=4u) code=0;
                    if(code==run_code) continue;
                    if(run_code) {
                        unsigned ink=rgb ? wave_rgb_palette[run_code] : wave_luma_palette[run_code];
                        if(ink) wave_tile(base_x+run_start,py,dx-run_start,1u,ink);
                    }
                    run_code=code; run_start=dx;
                }
            }
            if(run_code) {
                unsigned ink=rgb ? wave_rgb_palette[run_code] : wave_luma_palette[run_code];
                if(ink) wave_tile(base_x+run_start,py,dx-run_start,1u,ink);
            }
        }
    }
    CALL(0x1063acc1u,void,z62_u32)(0);
}

static void wave_clear_drawn(void)
{
    if(!wave_drawn_valid) return;
    if(CALL(0x106387f5u,z62_u32,void)()) return;
    wave_panel_tile(&wave_drawn_panel,0u,0u,wave_drawn_panel.w,wave_drawn_panel.h,0x2ed);
    CALL(0x1063acc1u,void,z62_u32)(0);
    wave_drawn_valid=0;
}

static int wave_draw(void)
{
    struct wave_panel panel=wave_panel_current();
    if(wave_drawn_valid && (panel.x!=wave_drawn_panel.x || panel.y!=wave_drawn_panel.y ||
                            panel.w!=wave_drawn_panel.w || panel.h!=wave_drawn_panel.h)) {
        wave_panel_tile(&wave_drawn_panel,0u,0u,wave_drawn_panel.w,wave_drawn_panel.h,0x2ed);
        wave_drawn_valid=0;
    }
    unsigned shooting=WAVE_MODE;
    unsigned mode=shooting==0u ? histogram_photo_mode() :
                 shooting==1u ? histogram_video_mode() : HISTOGRAM_DISPLAY_HIST;
    unsigned columns=wave_plot_columns(&panel), levels=wave_plot_levels(&panel);
    unsigned now=CALL(0x106317d5u,z62_u32,void)();
    if(!now) return 0;
    if(__atomic_exchange_n(&wave_lock,1,__ATOMIC_ACQUIRE)) return 0;
    const struct wave_meta *meta=&wave_meta[wave_bank];
    if(!wave_mode_matches(wave_generation) ||
       wave_generation!=__atomic_load_n(&wave_enabled,__ATOMIC_ACQUIRE) ||
       !wave_tick || now-wave_tick>400 ||
       meta->mode!=mode ||
       meta->columns!=columns || meta->levels!=levels) {
        __atomic_store_n(&wave_lock,0,__ATOMIC_RELEASE);
        return 0;
    }
    unsigned bank=wave_bank, tick=wave_tick;
    if(wave_drawn_valid && wave_drawn_tick==tick && wave_drawn_generation==wave_generation) {
        __atomic_store_n(&wave_lock,0,__ATOMIC_RELEASE);
        return 1;
    }
    wave_draw_panel(&panel,meta,&wave_maps[bank],bank,tick);
    __atomic_store_n(&wave_lock,0,__ATOMIC_RELEASE);
    wave_drawn_panel=panel;
    wave_drawn_tick=tick;
    wave_drawn_generation=wave_generation;
    wave_drawn_valid=1;
    return 1;
}

static z62_u32 hist_object(void)
{
    z62_u32 obj=WORD(HIST_OBJECT_SLOT);
    if (obj<0xc1800000u || obj>0xcfffffb0u || (obj&3u)) return 0;
    return obj;
}

static int hist_wave_target(z62_u32 obj)
{
#ifdef Z62_WAVE_RECORD_PAUSE
    if(HIST_BYTE(0xc18117a8u)==1u) return 0;
#endif
    return hist_blank_active && obj && obj==hist_object() && WAVE_MODE<=1u &&
           HIST_BYTE(0xc181dabdu)==0 && (WORD(0xc181d3ccu)&1u) &&
           HIST_BYTE(0xc202bf40u+0x19e)==2 &&
           WORD(0xc181d3acu) && CALL(0x10623dadu,z62_u32,void)()==0;
}

static z62_u32 hist_panel_paint(z62_u32 obj,z62_u32 next,z62_u32 c,z62_u32 d)
{
#ifdef Z62_WAVE_DIAG
    ++wave_diag_paint;
#endif
    if (!hist_wave_target(obj)) {
#ifdef Z62_WAVE_DIAG
        ++wave_diag_stock;
#endif
        return CALL(HIST_STOCK_PAINT,z62_u32,z62_u32,z62_u32,z62_u32,z62_u32)(obj,next,c,d);
    }
#ifdef Z62_WAVE_DIAG
    ++wave_diag_target;
#endif
    if (WORD(obj+0x28u)) return 1u;
#if !Z62_WITH_MODULE_CONFIG
    histogram_sample_worker();
#endif
    if (!wave_draw()) {
#ifdef Z62_WAVE_DIAG
        ++wave_diag_draw_fail;
#endif
        wave_panel_tile(&wave_panel_fixed,0u,0u,wave_panel_fixed.w,wave_panel_fixed.h,0x2ed);
        CALL(0x1063acc1u,void,z62_u32)(0);
        wave_drawn_valid=0;
    }
#ifdef Z62_WAVE_DIAG
    else ++wave_diag_draw_ok;
#endif
    return 1u;
}

static void hist_install_painter(z62_u32 obj,int custom)
{
    if (!obj) return;
    if (custom) {
        __atomic_store_n(&WORD(obj+0x4c),(z62_u32)hist_panel_paint,__ATOMIC_RELEASE);
    } else {
        z62_u32 expected=(z62_u32)hist_panel_paint;
        __atomic_compare_exchange_n(&WORD(obj+0x4c),&expected,HIST_STOCK_PAINT,0,
                                    __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
    }
}

static void hist_layout_update(z62_u32 obj)
{
    if(hist_blank_active && obj && hist_wave_target(obj)) {
        if(WORD(HIST_ORIGIN)==HIST_XY(HIST_X,HIST_Y)) {
            z62_u32 expected=HIST_FULL;
            if(__atomic_compare_exchange_n(&WORD(HIST_CORNER),&expected,HIST_SMALL,0,
                                           __ATOMIC_ACQ_REL,__ATOMIC_RELAXED))
                hist_small=1;
        }
        return;
    }
    if(hist_small) {
        z62_u32 expected=HIST_SMALL;
        __atomic_compare_exchange_n(&WORD(HIST_CORNER),&expected,HIST_FULL,0,
                                    __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
        hist_small=0;
    }
}

static z62_u32 hist_gui_update(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
#ifdef Z62_WAVE_DIAG
    ++wave_diag_gui;
#endif
    z62_u32 (*original)(z62_u32, z62_u32, z62_u32, z62_u32) =
        CALL(GUI_UPDATE, z62_u32, z62_u32, z62_u32, z62_u32, z62_u32);
    if (__atomic_exchange_n(&hist_updating, 1u, __ATOMIC_ACQUIRE)) return original(a,b,c,d);
    unsigned display=WAVE_MODE==0u ? histogram_photo_mode() :
                        WAVE_MODE==1u ? histogram_video_mode() : HISTOGRAM_DISPLAY_HIST;
    hist_blank_active=display!=HISTOGRAM_DISPLAY_HIST;
    if(!hist_blank_active) wave_clear_drawn();
    z62_u32 obj=hist_object();
    hist_install_painter(obj,hist_blank_active);
    unsigned session=__atomic_load_n(&wave_enabled,__ATOMIC_RELAXED);
    unsigned mode=WAVE_MODE;
    unsigned state=obj && hist_blank_active && mode<=1u ? 1u+2u*mode : 0u;
    if ((session&3u)!=state)
        __atomic_store_n(&wave_enabled,((session&~3u)+4u)|state,__ATOMIC_RELEASE);
    hist_layout_update(obj);
    z62_u32 result=original(a,b,c,d);
    hist_install_painter(obj,hist_blank_active);
    hist_layout_update(obj);
#if Z62_WITH_OPENGATE && Z62_RAW12_VIDEO && Z62_WITH_RAW12_HOOK_ONLY
    og_frame_border_update();
#endif
    framing_guide_update();
#if Z62_RAW12_VIDEO
    ei_indicator_update();
#endif
    __atomic_store_n(&hist_updating, 0u, __ATOMIC_RELEASE);
    return result;
}

z62_u32 histogram_monitor_ready(void)
{
    return WORD(GUI_UPDATE_SLOT)==GUI_UPDATE;
}

void histogram_monitor_install(void)
{
    __asm__ volatile("dmb sy" ::: "memory");
    WORD(GUI_UPDATE_SLOT)=(z62_u32)hist_gui_update;
}

Z62_PLUGIN_INSTALL(waveform)
{
    (void)api;
#if Z62_WITH_PORTRAIT && !Z62_PORTRAIT_NO_HOOKS && !Z62_PORTRAIT_LIVE_HOOK && (Z62_PORTRAIT_LIVE_PROBE_HOOK || Z62_PORTRAIT_LIVE_INVALIDATE_PROBE_HOOK)
    if(WORD(LIVE_UPDATE)!=(z62_u32)portrait_live_probe) return 5u;
#else
    if(!histogram_monitor_ready()) return 5u;
    histogram_monitor_install();
#endif
    return 0u;
}
