/* m14 ambience table101D5E64[14]: area0={51,0}, area1={52,53}.
 * GU4E41D4 is the existing map-ambience producer: it reads ctl+1C18
 * and submits kind13/slot2 through4E34A4. Keep that channel's native
 * priority, transition, deduplication and release; never start a second clock.
 * The private STQR remaps source51/52/53 to requests0/1/2.
 */
static void tainted_scene_audio(Cpu *c){
    if(c->r[1] && quest_active() && s.actor_valid){
        unsigned area=u8(s.actor+0x1054);
        if(area<2){
            unsigned request=area==0?0u:(s.swimming?2u:1u);
            put32(c->r[0]+0x1c18,request);
            static unsigned last=UINT32_MAX,events;
            if(request!=last){
                last=request;
                if(log_line && events++<12)log_line("[TaintedAudio] area=%u water=%u request=%u source_request=%u native_map_channel=1\n",
                    area,s.swimming,request,request==0?51u:request==1?52u:53u);
            }
        }
    }
    original(c,MAIN+0x4e41d4);
}
