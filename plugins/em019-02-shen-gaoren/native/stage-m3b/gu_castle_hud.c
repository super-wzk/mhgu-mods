#include "../stage-m1/shen_scope.h"
/* Extend the native castle eligibility result only for the bound test quest.
 * All native map26 behavior is retained, including its inactive-phase result.
 * The existing GU UI reads the actual durability; no overlay or fabricated bar.
 */
#include "../stage-m1/event3_native.h"
extern unsigned shen_game_base;
#define HUD_MAIN shen_game_base
extern int shen_facility_scope(void);
#define HF(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
typedef struct {unsigned quest,status,events,before,after,phase,blocked;} FortressGuState;
extern FortressGuState shen_fortress_gu;
unsigned shen_castle_hud_calls,shen_castle_hud_eligible;
/* Counts are display submissions, never evidence that a renderer drew them. */
unsigned shen_castle_ui_rows,shen_castle_ui_detail,shen_castle_ui_items;
static unsigned row_owner,detail_owner,item_owner;
static unsigned hud_global(unsigned off) {
    unsigned cell=HF(unsigned,HUD_MAIN,off);
    return cell?HF(unsigned,cell,0):0;
}
static unsigned single_fort(void) {
    unsigned q=hud_global(0x1838d28);
    return q && shen_facility_scope() &&
        shen_fortress_gu.status==1 && shen_fortress_gu.quest==q &&
        old_fort_quest(HF(unsigned,q,0xe0)) && HF(unsigned char,q,0x1776)==3?q:0;
}
static void show(unsigned ui,unsigned layer,unsigned yes) {
    ((void (*)(unsigned,unsigned,unsigned))(HUD_MAIN+0x56e528))(ui,layer,yes);
}
static void child(unsigned ui,unsigned layer,unsigned id,unsigned yes) {
    ((void (*)(unsigned,unsigned,unsigned,unsigned))(HUD_MAIN+0x56e530))(ui,layer,id,yes);
}
static const char *quest_text(unsigned id) {
    return ((const char *(*)(unsigned,unsigned,unsigned))(HUD_MAIN+0x55bcac))
        (hud_global(0x1838bd4),1,id);
}
static void label(unsigned ui,unsigned layer,unsigned id,const char *text) {
    ((void (*)(unsigned,unsigned,unsigned,const char *))(HUD_MAIN+0x56e808))(ui,layer,id,text);
}
static void percent(unsigned ui,unsigned layer,unsigned id,unsigned q) {
    unsigned value=((unsigned (*)(unsigned))(HUD_MAIN+0x3ae9b0))(q);
    ((void (*)(unsigned,unsigned,unsigned,const char *,...))(HUD_MAIN+0x56e7b8))
        (ui,layer,id,quest_text(13),10*((value+9)/10));
}
/* 57AD88 is the quest summary row writer. Its prologue has already executed.
 * Keep the original localized main-fort label and failure note; only one fort
 * exists in FU. Do not change the two native durability fields for presentation. */
unsigned shen_castle_rows_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned ui=f->r[0],index=f->r[1],q=single_fort();
    f->r[4]=ui; /* displaced MOV r4,r0 */
    if(index>4)return HUD_MAIN+0x57ad94;
    unsigned l=HF(unsigned,HUD_MAIN+0x162ff60,index*8);
    unsigned v=HF(unsigned,HUD_MAIN+0x162ff60,index*8+4);
    if(!q) {
        /* A menu instance can survive quest teardown. Undo our extra hiding
         * before its original writer handles the next task's rows. */
        if(ui==row_owner && index<2){show(ui,l,1);show(ui,v,1);}
        return HUD_MAIN+0x57ad94;
    }
    row_owner=ui;shen_castle_ui_rows++;
    show(ui,l,index<2);show(ui,v,index==0);
    if(index==0){label(ui,l,1,quest_text(12));percent(ui,v,1,q);}
    else if(index==1)label(ui,l,1,quest_text(11));
    f->r[0]=0;
    return HUD_MAIN+0x57af40; /* original balanced epilogue */
}
/* 614B14 mode3 -> 615210: retain all quest/time/reward fields and the normal
 * trailing target writer. Replace only the two-fort section. */
unsigned shen_castle_detail_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned ui=f->r[4],q=single_fort();
    if(!q) {
        if(ui==detail_owner){child(ui,25,10,1);child(ui,25,19,1);}
        f->r[0]=HF(unsigned,f->r[7],0); /* displaced LDR r0,[r7] */
        return HUD_MAIN+0x615380;
    }
    detail_owner=ui;shen_castle_ui_detail++;
    child(ui,25,9,1);child(ui,25,16,1);
    child(ui,25,10,0);child(ui,25,19,0);
    child(ui,25,11,1);
    label(ui,25,9,quest_text(12));label(ui,25,11,quest_text(11));
    percent(ui,25,16,q);
    return HUD_MAIN+0x615488;
}
/* 623D50 is the item-menu writer, not a continuously visible battle HUD.
 * The original caller already decided whether layer4F should be visible. */
unsigned shen_castle_items_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned ui=f->r[4],q=single_fort();
    if(!q) {
        if(ui==item_owner){show(ui,0x53,1);show(ui,0x54,1);}
        f->r[0]=HF(unsigned,HUD_MAIN,0x624404); /* displaced PC-relative LDR */
        return HUD_MAIN+0x6242d8;
    }
    item_owner=ui;shen_castle_ui_items++;
    show(ui,0x53,1);show(ui,0x54,0);
    label(ui,0x53,1,quest_text(12));percent(ui,0x53,2,q);
    return HUD_MAIN+0x6243c4;
}
unsigned shen_castle_hud_hook(void *unused,ShenNativeHookFrame *f) {
    (void)unused;
    unsigned quest=f->r[0],result=f->r[1];
    shen_castle_hud_calls++;
    if(f->r[2]==1 && quest && shen_fortress_gu.status==1 &&
       shen_fortress_gu.quest==quest && old_fort_quest(HF(unsigned,quest,0xe0)) &&
       HF(unsigned char,quest,0x1776)==3) {
        result=1;shen_castle_hud_eligible++;
    }
    f->r[0]=result; /* displaced MOV r0,r1, with scoped extension */
    return HUD_MAIN+0x3ae934;
}
