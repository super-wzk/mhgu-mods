/* Only called by the private 090C vtable. GU owns the stage collision entries.
 * Rebind the existing one-part entries at impact. Never touch an ARC buffer. */
extern void ash_fx_preload(void);
extern void ash_model(unsigned,unsigned,const float *);
extern void ash_plume(const float *);
typedef struct {
    float p[3],vx,vz,age;
    unsigned area,attack,hit,ended;
} AshStone;
static struct {
    unsigned actor,original[2],opened[2],hds,hts,view,broken,walk,seed,visible;
    float collapse,frame;
    AshStone stones[4];
} env;
static int ash_ready(unsigned res) {
    return res && (AT(unsigned,res,0x50)&0x51u)==1;
}
static void ash_walls(unsigned restore) {
    unsigned m=AT(unsigned,shen_game_base,0x21270e0);
    if(!m)return;
    unsigned table=AT(unsigned,m,0xc8);
    if(!table)return;
    for(unsigned k=0;k<2;k++) {
        unsigned from=env.original[k],to=env.opened[k];
        if(!ash_ready(from)||!ash_ready(to))continue;
        if(restore){unsigned tmp=from;from=to;to=tmp;}
        for(unsigned i=0;i<AT(unsigned,m,0xbc);i++){
            unsigned e=AT(unsigned,table,4*i);
            if(!e || AT(unsigned char,e,24)!=3 || AT(unsigned,e,84)!=from)continue;
            /* C19940 -> C1B084 releases the old ref, retains the new one.
             * C1B254 preserves the part transform for unchanged part count.
             * Both resources have identical bounds, groups and vertex IDs. */
            ((void(*)(unsigned,unsigned))(shen_game_base+0xc1b084))(e,to);
        }
    }
}
static void ash_gate(unsigned view,float elapsed,unsigned impact) {
    if(env.broken){
        if(env.collapse<5)env.collapse+=elapsed;
        if(view==3 || env.view==3)ash_walls(0);
    }
    if(impact==2 && !env.broken) {
        env.broken=1;
        ash_walls(0);
    }
    if(view!=3 || env.collapse>=5){
        if(env.visible)
            for(unsigned i=0;i<4;i++)ash_model(i,0,0);
        env.visible=0;
        return;
    }
    env.visible=1;
    if(impact){
        const float point[3]={-7800,500,-3542};
        ash_plume(point);
        if(impact==2){
            /* stage028.ovl +430, +440, +450 */
            const float dust[][3]={{-8300,1300,-3130},{-7740,-40,-3700},{-7740,-40,-2700}};
            for(unsigned i=0;i<3;i++)ash_plume(dust[i]);
        }
    }
    /* stage028.ovl +490..+5cf, local yaw 57 degrees, pitch -90.
     * FU gate timing is five 30 Hz updates. */
    static const float parts[][4]={
        {-8100,-100,-3040,-800},{-7470,-100,-4050,-800},
        {-8380,0,-3250,-1500},{-7740,400,-4260,-1000}};
    float f=env.collapse*.2f;
    float sn=f?sine(-1.57079637f*f):0,cs=f?cosine(-1.57079637f*f):1;
    const float s=.838670568f,c=.544639035f;
    for(unsigned i=0;i<4;i++){
        const float *p=parts[i];
        const float mat[]={c,0,-s,0, s*sn,cs,c*sn,0, s*cs,-sn,c*cs,0,
                           p[0],p[1]+p[3]*f,p[2],1};
        ash_model(i,i,mat);
    }
}
typedef struct {unsigned area;float l,r,b,t,x,y,z,s,c;} AshFall;
/* 81E2C696: open rectangles, 8272FCEC/FD18/FD34, converted to m51. */
static const AshFall falls[]={
 {2,-9130,-5130,-230,4770,-6630,3000,470,.09801714f,.99518473f},
 {2,-4130,-130,-230,4770,-2530,3200,3870,0,-1},
 {2,1870,6870,-1230,3770,3270,3100,-930,.5956993f,.8032075f},
 {3,-4700,-1700,-5700,1300,-2100,3360,-1900,-1,0},
 {3,-1700,1300,-1700,5300,-800,3250,3380,1,0},
 {4,-3500,500,-3400,-900,-3600,3200,-2700,1,0},
 {4,-3500,500,2100,5100,-3150,3200,3300,.98078528f,-.19509032f},
 {4,1000,3500,4100,8100,2000,3300,7600,0,-1}
};
static void ash_drop(unsigned area) {
    unsigned rec=AT(unsigned,env.actor,5160);
    float x=AT(float,rec,64),z=AT(float,rec,72);
    for(unsigned i=0;i<sizeof(falls)/sizeof(*falls);i++) {
        const AshFall *r=falls+i;
        if(area!=r->area || x<=r->l || x>=r->r || z<=r->b || z>=r->t)continue;
        for(unsigned j=0;j<4;j++)if(!env.stones[j].area) {
            /* Event 22:4, velocity row 4 + 8272FD60 variants, rotated
             * into the cliff's local yaw. Select only from source variants. */
            static const float offsets[][2]={{0,75},{20,88},{-20,88},{0,100}};
            const float *v=offsets[env.seed++&3];
            AshStone *st=env.stones+j;
            st->area=area;st->p[0]=r->x;st->p[1]=r->y;st->p[2]=r->z;
            st->vx=v[0]*r->c+v[1]*r->s;st->vz=v[1]*r->c-v[0]*r->s;
            ash_plume(st->p);
            return;
        }
        return;
    }
}
static void ash_clear_stone(unsigned i) {
    AshStone *st=env.stones+i;
    if(st->attack)shen_sdk_attack_cancel(env.actor,st->attack);
    ash_model(4+i,0,0);
    *st=(AshStone){0};
}
static void ash_flight(unsigned i,float dt,unsigned area) {
    AshStone *st=env.stones+i;
    if(!st->area)return;
    if(st->area!=area || st->ended){ash_clear_stone(i);return;}
    if(st->attack && shen_sdk_attack_contact(env.actor,st->attack)==2){
        shen_sdk_attack_cancel(env.actor,st->attack);st->attack=0;st->hit=1;
    }
    float before=st->age;
    st->age+=dt;
    if(st->age>200){ash_clear_stone(i);return;}
    Sweep sweep={.radius=250,.duration=1,.power=20,.amount=20};
    for(unsigned k=0;k<3;k++)sweep.previous[k]=st->p[k];
    float *p=st->p;
    /* Closed form of FU v += -10; y += v. No subdivision or lost tail. */
    p[0]+=st->vx*dt;p[2]+=st->vz*dt;
    p[1]-=5.f*dt*(st->age+before+1);
    if(st->age>=7 && before<7)ash_plume(p);
    /* Query from the top of the swept interval. A long update can end
     * below the ground, beyond the downward query's starting height. */
    float height,probe[]={p[0],sweep.previous[1],p[2]};
    if(st->age>5 && shen_sdk_floor(env.actor,probe,&height) && p[1]<=height+50){
        p[1]=height+50;st->ended=1;ash_plume(p);
        ash_model(4+i,0,0);
    }else{
        const float mat[]={1,0,0,0,0,1,0,0,0,0,1,0,p[0],p[1],p[2],1};
        ash_model(4+i,4,mat);
    }
    if(!st->attack && !st->hit && ash_ready(env.hts) && ash_ready(env.hds)){
        unsigned get=AT(unsigned,AT(unsigned,env.hds,0),0x44);
        const void *row=((const void*(*)(unsigned,unsigned))get)(env.hds,0);
        if(row)st->attack=shen_sdk_attack_spawn(env.actor,env.hts,row);
    }
    if(st->attack){
        for(unsigned k=0;k<3;k++)sweep.current[k]=p[k];
        shen_sdk_attack_sweep(env.actor,st->attack,&sweep);
    }
}
void ash_env_end(unsigned a) {
    if(!a || a!=env.actor)return;
    for(unsigned i=0;i<4;i++){
        if(env.stones[i].area)ash_clear_stone(i);
        ash_model(i,0,0);
    }
    if(env.broken)ash_walls(1);
    for(unsigned i=0;i<2;i++){release_resource(env.original[i]);release_resource(env.opened[i]);}
    release_resource(env.hts);release_resource(env.hds);
    env=(__typeof__(env)){0};
}
void ash_env_tick(unsigned a,unsigned walk,unsigned impact) {
    float dt=AT(float,a,28)*.5f;
    if(!(dt>0))return;
    unsigned area=AT(unsigned char,a,4180),view=((unsigned(*)(void))(shen_game_base+0x4971c))();
    if(!env.actor){
        env.actor=a;
        ash_fx_preload();
        env.hds=load(0x1892448,"ashen\\st028\\stone_hitdata");
        env.hts=load(0x1857810,"ashen\\st028\\stone_hitsize");
        env.opened[0]=load(0x2125dd4,"ashen\\st028\\open");
        env.opened[1]=load(0x2125dd4,"ashen\\st028\\open-shell");
    }
    if(env.actor!=a)return;
    if(view==3 || impact==2){
        if(!env.original[0])env.original[0]=load(0x2125dd4,"stage\\m51d\\m51a03d\\collision\\m51a03d-a-w00");
        if(!env.original[1])env.original[1]=load(0x2125dd4,"stage\\m51d\\m51a03d\\collision\\m51a03d-a-w00-shell");
    }
    ash_gate(view,dt,impact);
    unsigned alive=AT(unsigned char,a,29664)!=11 && AT(int,AT(unsigned,a,5160),0x370)>0;
    unsigned local=alive && area==view && area>=2 && area<=4?area:0;
    for(unsigned i=0;i<4;i++)ash_flight(i,dt,local);
    float frame=AT(float,a,1280);
    if(local && walk && view==env.view){
        float start=env.walk==walk && view==env.view?env.frame:0;
        float m=walk==3?44:146,n=walk==3?248:290;
        if(start>frame){
            if(start<m)ash_drop(local);
            if(start<n)ash_drop(local);
            start=0;
        }
        if(start<m && frame>=m)ash_drop(local);
        if(start<n && frame>=n)ash_drop(local);
    }
    env.walk=walk;env.frame=frame;env.view=view;
}
