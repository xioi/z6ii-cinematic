/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN. See ../host/LICENSE.z7ii-extensions.
 * Adapted from focal_length/display.c for the Z6II C1.70 live callback.
 * Reconcile the shared widget after stock rendering, without patching ROM.
 */
#define FOCAL_DESCRIPTOR 0xc1821400u
#define FOCAL_CONTROL 0xc18213d0u
#define FOCAL_WIDGET 60u

static u32 focal_depth,focal_before,focal_mode;
/* Track the widget and text we last submitted so the native GUI can retain
 * its layout and disabling the extension can clear the supplemental text. */
static u32 focal_value,focal_object,focal_output,focal_layout;
static char focal_text[16];

/* Some adapters report focal length only while the zoom ring is moving.
 * This sample belongs to the observed lens connection, not to a HUD widget. */
static u32 sampled_type,sampled_focal;

static u32 sample_lens(int enabled)
{
    if (!enabled) {
        sampled_type=sampled_focal=0;
        return 0;
    }
    u32 type=CALL(0x106373cbu,u32,u32)(0x2014);
    if (type!=sampled_type) {
        sampled_type=type;
        sampled_focal=0;
    }
    if (type==1 || type==3) {
        u32 sample=CALL(0x106373cbu,u32,u32)(0x2001);
        if (sample) sampled_focal=sample==0xffffffffu ? 0 : sample;
    }
    return sampled_focal;
}

static int focal_ready(void)
{
    return WORD(0x1094f7ccu+4*FOCAL_WIDGET)==FOCAL_DESCRIPTOR &&
        WORD(0x1094e8d8u+4*FOCAL_WIDGET)==0x1052aee3u &&
        WORD(FOCAL_DESCRIPTOR+0x2c)==FOCAL_CONTROL && BYTE(FOCAL_DESCRIPTOR+0x28)==1;
}

static int focal_text_current(u32 output)
{
    /* Native text slot 19 is shared with the stock focal renderer, which can
     * repaint the same object from the PZ snapshot between live passes. */
    u32 slot=BYTE(0xc181dc48u+19u*2u+(output==EVF_OUTPUT));
    u32 address=WORD(0xc2028884u+slot*12u+4u);
    if (address<0xc1800000u || address>0xd0000000u-sizeof(focal_text)) return 0;
    const volatile char *current=(const volatile char *)address;
    for (u32 i=0; i<sizeof(focal_text); ++i) {
        if (current[i]!=focal_text[i]) return 0;
        if (!focal_text[i]) return 1;
    }
    return 0;
}

static int native_power_zoom(void)
{
    return WORD(DISPLAY_SNAPSHOT+0x31c) && WORD(DISPLAY_SNAPSHOT+0x370);
}

static void submit_focal(u32 value,u32 object,u32 output,u32 layout,u32 style)
{
    u32 whole=value/10u,part=value%10u;
    if (part) CALL(0x103fc845u,u32,char *,const char *,u32,u32)(focal_text,"%d.%dmm",whole,part);
    else CALL(0x103fc845u,u32,char *,const char *,u32)(focal_text,"%dmm",whole);
    CALL(0x105268d5u,void,u32,u32,u32,const char *,u32)(19,FOCAL_WIDGET,0,focal_text,style);
    focal_value=value;
    focal_object=object;
    focal_output=output;
    focal_layout=layout;
}

/* Extend only the native focal-length text. The W/T bar and power-zoom
 * capability flags remain under the stock lens controller. Called on the GUI
 * task after the normal pass, so both paths use the same allocated object. */
__attribute__((noinline)) static void focal_update(void)
{
    if (!focal_ready()) return;
    /* A power-zoom lens owns the native text, even when the page is hidden. */
    if (native_power_zoom()) {
        sampled_type=sampled_focal=0;
        focal_object=focal_value=0;
        return;
    }
    const u32 mode=WORD(SHOOTING_MODE);
    u32 value=sample_lens(mode<=1 && focal_enabled());
    if (!value && !focal_object) return;
    u32 object=WORD(FOCAL_CONTROL+0x24);
    if (object!=focal_object) focal_object=focal_value=0;
    if (!ram_words(object,17)) {
        focal_value=0;
        return;
    }
    u32 output=active_live_output();
    u32 state=BYTE(DISPLAY_SNAPSHOT+0x1a7);
    if (!output || output!=focal_before || mode!=focal_mode || current_page()!=LIVE ||
        mode>1 || (mode ? state>3 : state!=0)) {
        focal_value=0;
        return;
    }
    if (display_work_pending() || !CALL(0x105260d7u,u32,void)()) return;
    /* This native query returns 1 when the selected page/bank excludes the
     * widget. Its query is conditional on the record's dirty byte. */
    u32 dirty=BYTE(FOCAL_CONTROL);
    BYTE(FOCAL_CONTROL)=1;
    u32 excluded=CALL(0x10525b1du,u32,u32)(FOCAL_WIDGET);
    BYTE(FOCAL_CONTROL)=dirty;
    if (excluded) {
        focal_value=0;
        return;
    }
    /* Recording may change the native layout without changing the text object. */
    u32 layout=mode*4+state;
    if ((!value && !focal_object) ||
        (value && value==focal_value && object==focal_object && output==focal_output && layout==focal_layout &&
         BYTE(FOCAL_CONTROL+1) && !CALL(0x10554cffu,u32,void)() && focal_text_current(output))) return;

    BYTE(FOCAL_CONTROL)=1;
    BYTE(FOCAL_CONTROL+1)=!!value;
    /* Preserve the native force-hidden contexts and page/output masks. */
    if (CALL(0x10557d4bu,u32,u32)(FOCAL_WIDGET)) {
        focal_value=0;
        return;
    }
    CALL(0x10557d17u,void,u32)(FOCAL_WIDGET);
    CALL(0x10525c35u,void,u32)(FOCAL_WIDGET);
    if (WORD(FOCAL_CONTROL+0x24)!=object) {
        focal_object=focal_value=0;
        return;
    }
    if (value && BYTE(FOCAL_CONTROL+1)) {
        WORD(object+0x40)=0x2ed;
        CALL(0x105260dfu,void,u32,u32)(FOCAL_WIDGET,0);
        submit_focal(value,object,output,layout,output==EVF_OUTPUT ? 0x2f8 : 1);
    } else {
        focal_object=focal_value=0;
    }
    if (CALL(0x105254abu,u32,void)() && !display_work_pending() &&
        active_live_output()==output && WORD(SHOOTING_MODE)==mode)
        CALL(0x10524627u,void,void)();
}
