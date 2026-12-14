/* D004 fixed-root skeletal preview. No guessed source AI, movement or hits. */
#include "dire_preview_clips.h"
static struct {
    unsigned index,keys,anchor;
    bool started,automatic;
    float previous;
} preview;
static void preview_reset(void) {
    memset(&preview,0,sizeof preview);preview.automatic=true;
}
static unsigned preview_keys(void) {
    DWORD pid=0;HWND window=GetForegroundWindow();
    if(!window || !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId() ||
       !(GetAsyncKeyState(VK_CONTROL)&0x8000))return 0;
    const int keys[]={VK_LEFT,VK_RIGHT,VK_HOME,VK_END,VK_PRIOR};unsigned bits=0;
    for(unsigned i=0;i<sizeof keys/sizeof keys[0];i++)
        if(GetAsyncKeyState(keys[i])&0x8000)bits|=1u<<i;
    return bits;
}
static void preview_title(void) {
    DWORD pid=0;HWND window=GetForegroundWindow();
    if(!window || !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId())return;
    char text[160];
    wsprintfA(text,"MHGU - Dire Miralis [%02u/64] clip %03u | %s | Auto %s",
        preview.index+1,dire_preview_clips[preview.index].logical,
        preview.anchor?"SHORE":"WATER",preview.automatic?"ON":"OFF");
    SetWindowTextA(window,text);
}
static bool preview_anchor(void) {
    uint32_t r=0;
    if(!invoke(0x7bdd4,dm.actor,0,0,0,&r) || !invoke(0x7fcbc,dm.actor,0,0,0,&r))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Tower's fixed-root preview contract. Point0 is source water origin;
     * point10 is source shore. This manual selector does not implement phases. */
    const float *xyz=dire_points[preview.anchor?10:0];
    memcpy((void*)(GB+dm.actor+0x40),xyz,12);
    memcpy((void*)(GB+dm.record+0x40),xyz,12);
    for(unsigned off=0x50;off<=0x5c;off+=4)put32(dm.record+off,off==0x54?0x8000:0);
    return true;
}
static bool preview_play(void) {
    const DirePreviewClip *clip=dire_preview_clips+preview.index;
    uint32_t args[]={dm.actor,0,clip->logical,0},r=0;float fp[]={0,0,1};
    if(!invoke(0x7e084,dm.actor,0,0,0,&r) || !invoke(0xbc8b0,dm.actor,0,0,0,&r) ||
       !call(0x954640,args,4,fp,3,&r))return dmcap_false(__FILE__,__func__,__LINE__);
    preview.previous=0;preview.started=true;
    preview_title();
    if(host_log)host_log("[DireMiralisPreview] %u/%u clip=%u frames=%u loop=%d anchor=%s auto=%u; skeletal preview, hit/FX/audio pending\n",
        preview.index+1,(unsigned)DIRE_PREVIEW_COUNT,clip->logical,clip->frames,clip->loop,
        preview.anchor?"source-shore10":"source-water0",preview.automatic);
    return true;
}
static void preview_dispatch(void) {
    unsigned keys=preview_keys(),pressed=keys&~preview.keys;preview.keys=keys;
    bool restart=false;
    if(pressed&1){preview.index=(preview.index+DIRE_PREVIEW_COUNT-1)%DIRE_PREVIEW_COUNT;restart=true;}
    if(pressed&2){preview.index=(preview.index+1)%DIRE_PREVIEW_COUNT;restart=true;}
    if(pressed&4)restart=true;
    if(pressed&8){preview.automatic=!preview.automatic;
        preview_title();
        if(host_log)host_log("[DireMiralisPreview] auto=%u\n",preview.automatic);}
    if(pressed&16){preview.anchor^=1;restart=true;}
    if(!preview_anchor()){block();return;}
    if(!preview.started || restart){if(!preview_play())block();return;}
    float frame=0;memcpy(&frame,(void*)(GB+dm.actor+0x500),4);
    const DirePreviewClip *clip=dire_preview_clips+preview.index;
    /* Native loops can wrap before done becomes true. End/wrap is driven by
     * actual model clock, independent of dispatch count or wall time. */
    bool ended=(u8(dm.actor+0x4b6)&4)!=0 || frame>=(float)(clip->frames-1) || frame<preview.previous;
    preview.previous=frame;
    if(preview.automatic && ended){preview.index=(preview.index+1)%DIRE_PREVIEW_COUNT;
        if(!preview_play())block();}
}
