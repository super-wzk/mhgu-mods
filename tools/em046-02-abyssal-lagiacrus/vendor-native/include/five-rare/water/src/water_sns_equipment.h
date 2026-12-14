#include "../build/weapon-swordshield/equipment/water_sns_equipment_data.h"
static void water_sns_attachment_hook(Cpu *c) {
    uint32_t actor=c->r[0];unsigned descriptor=c->r[1];
    unsigned motion=actor==s.actor && water_sns_active()?sns.logical:water_sns_net_motion(actor);
    unsigned clip=water_sns_clip(motion),mode=~0u;
    if(water_sns_type(actor) && !forced(actor) && ((actor==s.actor && s.swimming) || water_sns_net_remote(actor)) &&
       clip!=~0u && (descriptor==1 || descriptor==17)) {
        unsigned drawn=u8(actor+0x2749)&1;float frame=f32(actor+0x500);
        for(unsigned i=0;i<sizeof water_sns_attachments/sizeof water_sns_attachments[0];i++) {
            const WaterSnsAttachment *e=&water_sns_attachments[i];
            if(e->clip==clip && e->descriptor==descriptor && e->drawn==drawn && frame>=e->frame)mode=e->mode;
        }
    }
    if(mode!=~0u){c->r[0]=mode;return;}
    original(c,MAIN+0x288738);
}
