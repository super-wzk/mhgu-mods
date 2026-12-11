/* Read-only source-object adapter at the five existing9D6F8 callsites.
 * Native source selection:172C4C,173AB4,174C9C,176B58.
 *171B70:17147C flag precedence; only200000 without8000 reads parent+70.
 * Its native9DD40 category3 distributes threat, NOT single-player credit.
 * Pointer equality against the current four-player registry establishes a
 * slot only. This neither admits FU contribution nor changes GU damage/AI.
 */
typedef unsigned int HitU32;
#define HS(t,p,o) (*(t volatile *)((unsigned char *)(p)+(o)))
typedef struct {HitU32 site,attack,object,slot,resolution;int amount,kind;
    /* Category used by this native caller's9DD40 path. Does not prove that
     * call occurred for this contact; some paths have earlier admission. */
    HitU32 native_category;} GuHitSource;
/* resolution0 unknown path,1 no source in native branch,2 non-registry
 * object,3 unique live slot,4 ambiguous registry. slot255 is not player0. */
static void shen_gu_hit_source(HitU32 base,HitU32 site,HitU32 attack,HitU32 amount,
                               HitU32 mode,GuHitSource *out) {
    HitU32 source=0;
    *out=(GuHitSource){site,attack,0,255,0,(int)amount,(int)mode,255};
    if(!attack)return;
    unsigned type=HS(unsigned char,attack,0x10),parent_type=HS(unsigned char,attack,0x6e);
    switch(site) {
    case 0x171b70: {
        unsigned flags=HS(HitU32,attack,0x30);out->native_category=3;
        if(!(flags&0x8000) && (flags&0x200000))source=HS(HitU32,attack,0x70);
        break;
    }
    case 0x1733b8:
        out->native_category=1;
        if(type==1)source=HS(HitU32,attack,0xc);
        else if(parent_type==1)source=HS(HitU32,attack,0x70);
        break;
    case 0x174208:case 0x17777c:
        out->native_category=0;
        if(type==0)source=HS(HitU32,attack,0xc);
        else if(parent_type==0)source=HS(HitU32,attack,0x70);
        break;
    case 0x175300:
        out->native_category=2;
        if(type==3)source=HS(HitU32,attack,0xc);
        else if(parent_type==3)source=HS(HitU32,attack,0x70);
        break;
    default:return;
    }
    out->object=source;out->resolution=source?2:1;
    if(!source)return;
    HitU32 list=HS(HitU32,base+0x1885b58,0);
    if(!list)return;
    for(unsigned i=0;i<4;i++)if(HS(HitU32,list,0x1c+4*i)==source) {
        if(out->resolution==3){out->slot=255;out->resolution=4;return;}
        out->slot=i;out->resolution=3;
    }
}
