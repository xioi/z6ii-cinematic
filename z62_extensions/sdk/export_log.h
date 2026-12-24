/* SPDX-License-Identifier: MIT
 * Manual export for Z6II C 1.70. Based on JKWTCN/z7ii-extensions diagnostics
 * (Copyright 2026 JKWTCN, see ../host/LICENSE.z7ii-extensions).
 * Only the config worker touches the file object and the cache-aligned buffer.
 */
#ifndef Z62_EXPORT_LOG_H
#define Z62_EXPORT_LOG_H
enum { LOG_OK=0x043a0080u, LOG_MISSING=0x043a0084u, LOG_CAPACITY=4096 };
static _Alignas(64) char log_data[LOG_CAPACITY];
static z62_u32 log_size,log_serial,log_probes,log_scan;
static char log_drive;
static char log_result[8]="---";

static void log_append(const char *s)
{
    while(*s && log_size<LOG_CAPACITY) log_data[log_size++]=*s++;
}

static void log_number(const char *key,z62_u32 value)
{
    char digits[11],*p=digits+10;
    *p=0;
    do { *--p=(char)('0'+value%10u); value/=10u; } while(value);
    log_append(key);
    log_append("=");
    log_append(p);
    log_append("\r\n");
}

static void log_collect(const char *path)
{
    log_size=0;
    log_append("log_version=1\r\ncamera=Z6II\r\nfirmware=C1.70\r\nmodule=Z62-L10N-DG1\r\nfile=");
    log_append(path);
    log_append("\r\n[boot]\r\n");
    log_number("host_abi",Z62_ABI);
    log_number("module_entry_ms",log_start_ms);
    log_number("config_load_ms",log_config_ms);
    log_number("menu_ready_ms",log_menu_ms);
    log_number("elapsed_ms",log_now()-log_start_ms);
    log_number("config_status",z62_user_config_last_status());
    log_number("config_drive_ascii",z62_user_config_volume);
    log_append("[display]\r\n");
#if Z62_WITH_MENU_LOCALE
    log_number("locale_ready",z62_labels_ready);
#else
    log_number("locale_ready",0);
#endif
#if Z62_WITH_GRID
    log_number("grid_style",selected_style);
#endif
#ifdef Z62_BATTERY_PERCENT
    log_number("battery_enabled",battery_enabled());
    if(battery_sampled && battery_percent<=100u) log_number("battery_pct",battery_percent);
#endif
#ifdef Z62_FOCAL_LENGTH
    log_number("focal_enabled",focal_enabled());
    log_number("lens_type",sampled_type);
    log_number("focal_raw",sampled_focal);
#endif
#if Z62_WITH_WAVEFORM
    log_number("histogram_mode",histogram_mode());
    log_number("guide_mode",framing_guide_mode());
#endif
#if Z62_WITH_PORTRAIT
    log_append("[focus]\r\n");
    log_number("color_candidates",log_focus_candidates);
    log_number("last_width",log_focus_w);
    log_number("last_height",log_focus_h);
#endif
    log_append("[movie]\r\n");
    log_number("limit_extension",Z62_WITH_MOVIE);
    log_number("auto_orientation",Z62_WITH_MOVIE_ROTATION);
    log_number("raw_module",Z62_RAW12_VIDEO);
#if Z62_RAW12_VIDEO
    log_number("raw_enabled",z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u));
    log_number("suppress_mov",z62_raw12_suppress_mov());
    log_number("opengate",z62_opengate_kind());
    log_number("ei_step",z62_ei_raw_step());
    log_number("width",rv_width);
    log_number("height",rv_height);
    log_number("bit_depth",rv_bit_depth);
    log_number("produced",rv_produced);
    log_number("written",rv_written);
    log_number("dropped",rv_dropped);
    log_number("dma_fail",rv_dma_fail);
    log_number("stop_cause",rv_stop_cause);
    log_number("error",rv_error);
    log_number("file_index",rv_file_index);
    log_number("write_ticks",rv_write_ticks);
#endif
    log_append("[end]\r\n");
}

#ifndef Z62_LOG_TEST
static z62_u32 log_probe(const char *path)
{
    z62_u32 file[10];
    for(z62_u32 i=0;i<10;++i) ((volatile z62_u32 *)file)[i]=0;
    MODULE_CONFIG_CALL(0x104d67a5u,void,z62_u32 *,const char *)(file,path);
    z62_u32 status=MODULE_CONFIG_CALL(0x104d67a9u,z62_u32,z62_u32 *,z62_u32,z62_u32)(file,0,0);
    if(status==LOG_OK && MODULE_CONFIG_CALL(0x104d6835u,z62_u32,z62_u32 *)(file)!=LOG_OK)
        return 0;
    return status;
}

static int log_save(const char *path)
{
    int fd=MODULE_CONFIG_CALL(0x105c1897u,int,const char *,z62_u32)(path,0);
    if(fd<0) return 0;
    struct { z62_u32 kind; const void *buffer; z62_u32 capacity; } req={1,log_data,log_size};
    MODULE_CONFIG_CALL(0x1034bdadu,void,void *,z62_u32)(log_data,(log_size+63u)&~63u);
    z62_u32 actual=0;
    z62_u32 status=MODULE_CONFIG_CALL(0x105c17e5u,z62_u32,int,void *,z62_u32,z62_u32 *)(fd,&req,log_size,&actual);
    z62_u32 closed=MODULE_CONFIG_CALL(0x105c1749u,z62_u32,int)(fd);
    return !status && actual==log_size && !closed;
}

static int log_recording(void)
{
#if Z62_RAW12_VIDEO
    if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&rv_stop_requested,__ATOMIC_ACQUIRE)) return 1;
#endif
    return *(const volatile unsigned char *)0xc18117a8u==1;
}

static void log_display(const char *message)
{
    z62_menu_dynamic_label(message,LOG_VALUE_SLOT,2u);
    z62_menu_update_row_value(&module_config_menu,log_row,LOG_VALUE_SLOT);
}
#endif

static void log_finish(const char *message)
{
    log_scan=0;
    log_display(message);
    __atomic_store_n(&log_pending,0u,__ATOMIC_RELEASE);
}

/* The host ABI has no drive field. Mirror its B then A search at export time.
 * Probe in small batches so a crowded card cannot monopolize the menu worker. */
static void log_worker(void)
{
    if(log_recording()) { log_finish("REC"); return; }
    if(!log_scan) {
        log_display("...");
        if(log_probe("B:\\Z62APP.BIN")==LOG_OK) log_drive='B';
        else if(log_probe("A:\\Z62APP.BIN")==LOG_OK) log_drive='A';
        else { log_finish("CARD"); return; }
        log_scan=1;
        log_probes=0;
    }
    char path[16]="B:\\Z62DG000.LOG";
    path[0]=log_drive;
    for(z62_u32 batch=0;batch<8u;++batch) {
        z62_u32 n=log_serial;
        path[8]=(char)('0'+n/100u);
        path[9]=(char)('0'+n/10u%10u);
        path[10]=(char)('0'+n%10u);
        z62_u32 status=log_probe(path);
        if(status==LOG_OK) {
            log_serial=(n+1u)%1000u;
            if(++log_probes==1000u) { log_finish("FULL"); return; }
            continue;
        }
        if(status!=LOG_MISSING) { log_finish("STAT"); return; }
        log_collect(path);
        if(log_size>=LOG_CAPACITY) { log_finish("SIZE"); return; }
        if(log_recording()) { log_finish("REC"); return; }
        if(!log_save(path)) { log_finish("ERR"); return; }
        log_result[0]=log_drive;
        log_result[1]=':';
        for(z62_u32 i=0;i<3u;++i) log_result[i+2]=path[i+8];
        log_result[5]=0;
        log_serial=(n+1u)%1000u;
        log_finish(log_result);
        return;
    }
}
#endif
