#include "../build/weapon-lightbowgun/motion-development/water_lbg_attachment_data.h"
#include "../build/weapon-heavybowgun/motion-development/water_hbg_attachment_data.h"
static unsigned water_hbg_attachment_mode(unsigned motion,bool drawn,bool blending,float frame) {
    unsigned mode=~0u;
    for(unsigned i=0;i<sizeof water_hbg_attachments/sizeof *water_hbg_attachments;i++) {
        const __typeof__(*water_hbg_attachments) *e=&water_hbg_attachments[i];
        if(e->motion==motion && e->drawn==drawn && e->blending==blending && frame>=e->frame)mode=e->mode;
    }
    return mode;
}
/* GU type6's visual descriptor is6, JP type6's is4. Both native parent
 * consumers use mode1=joint8 (hand), mode2=joint2 (back). Keep the source
 * clip/frame/drawn/blend selector, not the unconverted source event tags. */
static unsigned water_lbg_attachment_mode(unsigned motion,bool drawn,bool blending,float frame) {
    unsigned mode=~0u;
    for(unsigned i=0;i<sizeof water_lbg_attachments/sizeof *water_lbg_attachments;i++) {
        const __typeof__(*water_lbg_attachments) *e=&water_lbg_attachments[i];
        if(e->motion==motion && e->drawn==drawn && e->blending==blending && frame>=e->frame)
            mode=e->mode;
    }
    return mode;
}
static void water_weapon_attachment_hook(Cpu *c) {
    uint32_t actor=c->r[0];
    bool local=actor==s.actor && s.swimming && water_lbg_active() && private_action(actor);
    if(c->r[1]==6 && water_lbg_type(actor) && !forced(actor) &&
       (local || water_lbg_net_remote(actor))) {
        unsigned motion=local?lbg.logical:water_lbg_net_motion(actor);
        unsigned mode=(water_hbg_type(actor)?water_hbg_attachment_mode:water_lbg_attachment_mode)(motion,(u8(actor+0x2749)&1)!=0,
            f32(actor+0x4f4)>0,f32(actor+0x500));
        if(mode!=~0u){c->r[0]=mode;return;}
    }
    /* Preserve the already verified separate sword/shield dispatch. */
    water_sns_attachment_hook(c);
}
