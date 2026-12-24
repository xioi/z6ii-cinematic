/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../z62_extensions/sdk/z62.h"
#define Z62_LOG_TEST 1
#define Z62_WITH_MOVIE 1
#define Z62_WITH_MOVIE_ROTATION 1
#define Z62_RAW12_VIDEO 0
static z62_u32 log_start_ms=100,log_config_ms=13,log_menu_ms=21;
static z62_u32 log_pending,z62_user_config_volume='B';
static z62_u32 log_now(void) { return 350; }
static z62_u32 z62_user_config_last_status(void) { return 0; }
static char card,display[16],saved[16];
static unsigned occupied[1000],saving,rec,probe_error,write_fail;
static int log_recording(void) { return rec; }
static void log_display(const char *message) { strcpy(display,message); }
static z62_u32 log_probe(const char *);
static int log_save(const char *);
#include "../z62_extensions/sdk/export_log.h"

static unsigned sequence(const char *path)
{
    unsigned n=1000;
    assert(strlen(path)==15 && path[0]==card && !strcmp(path+11,".LOG"));
    assert(sscanf(path+1,":\\Z62DG%3u",&n)==1 && n<1000);
    return n;
}
static z62_u32 log_probe(const char *path)
{
    if(!strcmp(path+1,":\\Z62APP.BIN")) return path[0]==card ? LOG_OK : LOG_MISSING;
    if(probe_error) return 0;
    return occupied[sequence(path)] ? LOG_OK : LOG_MISSING;
}
static int log_save(const char *path)
{
    ++saving;
    unsigned n=sequence(path);
    assert(!occupied[n]);
    if(write_fail) return 0;
    occupied[n]=1;
    strcpy(saved,path);
    assert(log_size<LOG_CAPACITY);
    log_data[log_size]=0;
    assert(strstr(log_data,"elapsed_ms=250\r\n") && strstr(log_data,path));
    assert(!strcmp(log_data+log_size-7,"[end]\r\n"));
    return 1;
}
static void request(const char *expected)
{
    log_pending=1;
    for(int i=0;i<126 && log_pending;++i) log_worker();
    assert(!log_pending && !strcmp(display,expected));
}
int main(void)
{
    request("CARD");
    card='A';
    rec=1; request("REC"); rec=0;
    probe_error=1; request("STAT"); probe_error=0;
    assert(!saving);
    occupied[0]=1;
    request("A:001");
    assert(!strcmp(saved,"A:\\Z62DG001.LOG"));
    request("A:002");
    write_fail=1; request("ERR"); write_fail=0;
    card='B';
    log_serial=999;
    request("B:999");
    request("B:003");
    for(int i=0;i<1000;++i) occupied[i]=1;
    request("FULL");
    assert(saving==5);
    puts("export log tests passed");
}
