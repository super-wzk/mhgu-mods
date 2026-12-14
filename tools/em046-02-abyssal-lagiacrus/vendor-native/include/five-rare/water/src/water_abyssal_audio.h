/* Cafe MSS92: two environment-tagged voices. A033's supported combat is
 * wholly underwater, so select the local listener's environment at the
 * authored event. Native MSS owns the frame cursor, repeats and cancellation;
 * native sound objects own position, mixing and release. Surface-crossing
 * crossfades for sustained voices are not reproduced by this event adapter. */
static unsigned source_audio_pairs,source_audio_posts,source_audio_missing;
static bool source_audio_listener_underwater(void) {
    uint32_t manager=read32(MAIN+0x1885b58),hunter=0;
    if(!manager)return false;
    /* This getter cannot re-enter any monster hook. An authored frame0
     * command may arrive synchronously inside play(); preserve that outer
     * bridge instead of silently losing its sound. */
    bool outer=in_call;in_call=false;
    bool ok=invoke(0x276278,manager,0,0,0,&hunter);in_call=outer;
    if(!ok || !hunter)return false;
    return u8(hunter+0x2505)==2 && u8(hunter+0x1054)!=0;
}
static void source_audio_world(unsigned id,const float position[3]) {
    uint32_t manager=read32(MAIN+0x1896f5c),r=0;
    if(!manager || !effect_scratch)return;
    memcpy((void*)(GB+effect_scratch+448),position,12);
    uint32_t args[]={manager,id,ab.actor,effect_scratch+448,u8(ab.actor+4180),0};
    if(call(0x4efb98,args,6,NULL,0,&r))source_audio_posts++;
}
static void sound_command_hook(Cpu *c) {
    uint32_t slot=c->r[0],component=c->r[1],command=c->r[2];
    if(!span(component,356+4) || !span(command,28) ||
       !private_actor(read32(component+356)) || u8(command)!=92 ||
       u8(command+1)!=1) {original(c,MAIN+0x4d74f8);return;}
    /* All226 source92 commands use (s16,s16,u16,s16). Keep the resource
     * enable and native slot-selection checks from4D74F8. No frame scan. */
    if(slot>4 || u8(command+2)!=4 || read32(command+4)!=3 ||
       read32(command+8)!=3 || read32(command+12)!=6 || read32(command+16)!=3) {
        source_audio_missing++;c->r[0]=0;return;
    }
    unsigned channel=read32(component+48+4*slot);
    uint32_t selected=channel<=4?read32(component+336+4*channel):0;
    uint32_t resource=selected?read32(selected+100):0;
    if(!resource || u8(resource+11)!=1){c->r[0]=0;return;}
    Cpu *old=active_cpu;active_cpu=c;
    bool underwater=source_audio_listener_underwater();
    int id=(int16_t)u16(command+20+(underwater?2:0));
    source_audio_pairs++;
    if(id>=0) {
        /* Feed the selected source voice back to the original MSS99 case.
         * This works in nested playback callbacks too, without another
         * bridge, a new event queue or a second sound clock. */
        uint8_t native[24]={99,1,3,0};
        uint32_t types[3]={3,6,3};memcpy(native+4,types,12);
        uint16_t values[3]={(uint16_t)id,u16(command+24),u16(command+26)};
        memcpy(native+16,values,6);
        uint32_t sp=c->r[13],temporary=(sp-32)&~15u;
        uint8_t saved[32];memcpy(saved,(void*)(GB+temporary),32);
        memcpy((void*)(GB+temporary),native,sizeof native);
        c->r[13]=temporary;c->r[2]=temporary;
        original(c,MAIN+0x4d74f8);
        c->r[13]=sp;memcpy((void*)(GB+temporary),saved,32);
        source_audio_posts++;
    }
    if(log_line && source_audio_pairs<=8)log_line(
        "[WaterAudio] source92 event=%u underwater=%u request=%d native_cursor=1 double_play=0 posts=%u failed=%u\n",
        source_audio_pairs,underwater,id,source_audio_posts,source_audio_missing);
    active_cpu=old;c->r[0]=0;
}
