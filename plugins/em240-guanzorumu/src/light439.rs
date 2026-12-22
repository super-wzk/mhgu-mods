//! st439, decoded PAC[31] +0x1a0. Event 1 -> light 1, event 3 -> light 2.
//! PC st439-hd v3.4 + cHse event 1. The original sky groups share this clock.
//! No object address survives a stage tick.
use mhgu_sdk::{scene::Scene,sync::Shared};
type Colors=[[f32;3];8];
const OFFSETS:[u32;8]=[160,192,224,240,256,288,320,336];
const DAY:Colors=[
    [0.9682400226593018, 0.9879999756813049, 0.978119969367981],
    [0.41599997878074646, 0.49399998784065247, 0.41599997878074646],
    [0.29899999499320984, 0.29899999499320984, 0.25999999046325684],
    [0.29899999499320984, 0.29899999499320984, 0.25999999046325684],
    [0.9682400226593018, 0.9879999756813049, 0.978119969367981],
    [0.41599997878074646, 0.49399998784065247, 0.41599997878074646],
    [0.29899999499320984, 0.29899999499320984, 0.25999999046325684],
    [0.29899999499320984, 0.29899999499320984, 0.25999999046325684],
];
const BASE:[[f32;3];4]=[    [0.9900000095367432,1.0,0.9800000190734863],
    [0.3199999928474426,0.3799999952316284,0.3199999928474426],
    [0.23000000417232513,0.23000000417232513,0.20000000298023224],
    [0.10000000149011612,0.10000000149011612,0.10000000149011612]];
const STORM:[[u8;3];4]=[    [175,172,180],
    [48,48,51],
    [33,31,33],
    [26,26,26]];
const DEATH:[[u8;3];4]=[    [81,81,82],
    [24,24,25],
    [33,31,33],
    [26,26,26]];

struct State { event:u8, age:f32, sky_origin:f32, origin:Colors, reported:u32, storm_sampled:bool }
static TRACK:Shared<State>=Shared::new(State{event:0,age:0.,sky_origin:0.,origin:DAY,reported:0,storm_sampled:false});

fn sky_progress(s:&State)->f32 {
    let t=((s.age as u32)&!1) as f32;
    match s.event {
        1=>(t/600.).min(1.),
        3=>s.sky_origin*(1.-((t-360.)/360.).clamp(0.,1.)),
        _=>0.,
    }
}
pub fn sky_group()->u16 {
    TRACK.with(|s|1+(sky_progress(s)*12.+0.5) as u16)
}

// Camera teardown may run after the quest scene has changed. An area
// number also exists in the hub. Check the live scene before touching SDL.
pub fn in_arena() -> bool {
    matches!(Scene::current(), Some(Scene::Quest(q))
        if q.map_id().0 == crate::stage439::MAP_ID.0 && q.area() == 1)
}

pub fn start(event:u8) {
    if event == 0 { CLOUD.with(|last| *last = None); }
    TRACK.with(|s| {
        if s.event!=event {
            s.sky_origin=sky_progress(s);
            s.origin=if event==3 {sample(s.event,s.age,s.origin)} else {DAY};
            s.event=event;
            s.reported=0;
            s.storm_sampled=false;
            s.age=0.;
        }
    });
}

// st439 NSO 1501 event 1/3 op4, mesh 27, cHse tracks 3/9.
// It's a local spline template (0x4004), not a world-sized sky quad.
// Carry its white/alpha envelope through stage-only sky, fog and fill.
fn pulse(event:u8,age:f32)->f32 {
    let tri=|center:f32| (1.-(age-center).abs()/10.).max(0.);
    match event {
        1=>(110.*tri(200.)+160.*tri(600.)+110.*tri(800.)+60.*tri(1000.))/255.,
        3=>60.*tri(200.)/255.,
        _=>0.,
    }
}
fn sample(event:u8,age:f32,origin:Colors)->Colors {
    if event==0 || (event==3 && age>=720.0) {return DAY;}
    // FZ 81F77EF4, 81F7B940. The last multi-key record fades back out.
    let t=((age as u32)&!1) as f32;
    let u=if event==3 {(t/360.0).min(1.0)} else {0.0};
    let weight=if event==3 {1.0-((t-360.0)/360.0).max(0.0).min(1.0)} else {(t/600.0).min(1.0)};
    // st439 PAC[0]+376h, [31]+23Dh and st439-hd PAC[0]+16/32, [2]+72.
    // GU has a single shared fill/ambient setup. Preserve the original
    // fill-to-key and ambient-to-key ratios when replacing the SD key by HD.
    // The two HD banks (+2198/+21A4) are alternatives, never additive.
    let luma=|v:[f32;3]|v[0]*0.2126+v[1]*0.7152+v[2]*0.0722;
    let sun=lerp(SUN,RED,weight);
    let indirect=if event==1 {
        let energy=|v:[f32;4]|luma([v[0],v[1],v[2]])*v[3];
        let sd=lerp(BASE[0],STORM[0].map(|c|f32::from(c)/255.),weight);
        (energy(sun)/energy(SUN))/(luma(sd)/luma(BASE[0]))
    }else{1.};
    let mut out=DAY;
    for j in 0..8 {
        // RGB 0/1/2 are the three source diffuse groups. GU shares the last
        // contribution across both hemi lobes. Specular has no matching field here.
        let group=(j%4).min(2);
        // The first HD directional key animates unpremultiplied color and strength separately.
        if group==0 && event==1 {
            for c in 0..3 {out[j][c]=sun[c]*sun[3]*1.30;}
            continue;
        }
        let gain=luma(DAY[j])/(255.*luma(BASE[group]));
        for c in 0..3 {
            let from=if event==3 {origin[j][c]} else {f32::from(STORM[group][c])*gain};
            let target=from+(f32::from(DEATH[group][c])*gain-from)*u;
            out[j][c]=(DAY[j][c]+(target-DAY[j][c])*weight)*indirect;
        }
    }
    out
}

const SUN:[f32;4]=[0.9800000190734863, 1.0, 0.9900000095367432, 0.7599999904632568];
const RED:[f32;4]=[1.0, 0.9900000095367432, 0.9599999785423279, 0.6800000071525574];
const HAZE:[f32;3]=[0.18823499977588654, 0.18823499977588654, 0.18823499977588654];
const DARK_HAZE:[f32;3]=[0.1899999976158142, 0.1899999976158142, 0.1899999976158142];
const BLOOM:[f32;4]=[0.36000001430511475, 0.11999999731779099, 0.10999999940395355, 0.07999999821186066];
const DARK_BLOOM:[f32;4]=[0.3199999928474426, 0.20000000298023224, 0.20000000298023224, 0.1899999976158142];
const CURVE:[f32;6]=[0.0, 1.0, 0.4000000059604645, 1.059999942779541, 1.0, 1.0];
const DARK_CURVE:[f32;6]=[0.0, 0.8500000238418579, 0.7300000190734863, 1.090000033378601, 1.0, 1.0];
// GU m75d PL01/EM01 and StageDataSet light1 use different diffuse
// units (Y=2.0 and Y=1.3). Retain this ratio only for actor lights.
const ACTOR_TO_STAGE:f32=2.0/1.3;

// The PC import at 115D2450 is D3DXVec2CatmullRom. Source Y is a gain.
// GU 8C7058 consumes 8 X values then 8 output Y values per channel.
fn lerp<const N:usize>(a:[f32;N],b:[f32;N],t:f32)->[f32;N] {
    core::array::from_fn(|i|a[i]+(b[i]-a[i])*t)
}
fn tone(t:f32)->[f32;16] {
    let [_,a,x,b,_,c]=lerp(CURVE,DARK_CURVE,t);
    let mut values=[0.;16];
    for i in 0..8 {
        let (pos,u,p,q,r,s)=if i<4 {
            let u=i as f32/3.;
            (x*u,u,2.*a-2.*b+c,a,b,c)
        } else {
            let u=(i-3) as f32/4.;
            (x+(1.-x)*u,u,a,b,c,2.*c-2.*b+a)
        };
        let gain=q+0.5*u*((r-p)+u*((2.*p-5.*q+4.*r-s)+u*(3.*(q-r)+s-p)));
        // D3DXVec2CatmullRom interpolates both coordinates. Uniformly
        // stepping only X used to put the gain at the wrong input luminance.
        let (p,q,r,s)=if i<4 {(1.-2.*x,0.,x,1.)}else{(0.,x,1.,2.-2.*x)};
        let key=q+0.5*u*((r-p)+u*((2.*p-5.*q+4.*r-s)+u*(3.*(q-r)+s-p)));
        values[i]=if i==0 || i==7 {pos} else {key};
        values[8+i]=(values[i]*gain).min(1.);
    }
    values
}

// Only typed objects from this area's loaded SDL. Never retain an actor, resource or render pointer.
struct List { text:u32, stage:u32, sdl:u32 }
impl List {
    fn live(&self,p:u32)->Option<u32> {
        (p!=0 && matches!(unsafe{((p+12) as *const u32).read_unaligned()}&7,1|2)).then_some(p)
    }
    fn cached(&self,no:u32)->Option<u32> {
        let get:unsafe extern "C" fn(u32,u32)->u32=unsafe{core::mem::transmute(self.text+0x505dc0)};
        self.live(unsafe{get(self.stage,no)})
    }
    fn named(&self,ty:u32,name:&core::ffi::CStr)->Option<u32> {
        unsafe {
            let find:unsafe extern "C" fn(u32,u32,*const core::ffi::c_char)->i32=core::mem::transmute(self.text+0x9680bc);
            let get:unsafe extern "C" fn(u32,u32)->u32=core::mem::transmute(self.text+0x967354);
            let index=find(self.sdl,self.text+ty,name.as_ptr());
            if index<0 {return None;}
            self.live(get(self.sdl,index as u32))
        }
    }
}

unsafe fn set<const N:usize>(p:u32,v:[f32;N]) {
    let dst=p as *mut [f32;N];
    unsafe { if dst.read_unaligned()!=v {dst.write_unaligned(v);} }
}

// Identity and the last authored values only. Each write resolves the live
// node again. Never restore over another writer or into an old scene.
static CLOUD:Shared<Option<(u32,f32,f32)>>=Shared::new(None);
// Same typed lookup as GU 505B40. Restrict writes to the calibrated m75d Area 1 SDL.
unsafe fn apply(list:&List,colors:Colors,t:f32,flash:f32,storm:f32)->u32 {
    // The terrain is already modulated by track 8 in its vertex stream.
    // Match its *indirect* luminance ratio to the HD key instead of
    // multiplying the SD dimming into both. Retain each channel's hue.
    // Do not write these values into PL01 or EM01.
    let mut terrain=colors;
    let y=|v:[f32;3]|v[0]*0.2126+v[1]*0.7152+v[2]*0.0722;
    for i in 0..8 {
        let lane=i%4;
        let rel=y(colors[i-lane])/y(DAY[i-lane]);
        let gain=if lane==0 {1.}else{
            1.+storm*(rel*y(DAY[i])/y(colors[i])-1.)
        };
        terrain[i]=core::array::from_fn(|k|colors[i][k]*gain+DAY[i][k]*flash);
    }
    let Some(data)=list.cached(0) else {return 0;};
    let Some(fog)=list.named(0x2120ec4,c"ColorFog") else {return 0;};
    unsafe {
        let [near,far]=((fog+392) as *const [f32;2]).read_unaligned();
        let alpha=((fog+404) as *const f32).read_unaligned();
        let weight=crate::camera::cloud_weight();
        let accepted=CLOUD.with(|last| {
            if near!=0. || ((far!=40000. || alpha!=0.48) && *last!=Some((fog,far,alpha))) {
                *last=None;return false;
            }
            // Adapt st439 HD height haze to the GU distance fog during the fall.
            let end=40000./(1.+(40000./1050.-1.)*weight);
            let density=0.48+(1.-0.48)*weight;
            if weight>0. || last.is_some() {
                set(fog+396,[end]);
                set(fog+404,[density]);
            }
            *last=(weight>0.).then_some((fog,end,density));
            true
        });
        if !accepted {return 0;}
        let haze=lerp(lerp(HAZE,DARK_HAZE,t),[0.30,0.29,0.26],weight);
        set(fog+416,lerp(haze,[1.;3],flash));
        // m75d original light1-inf2 has Y=.825824, not the key-light power.
        // Use its own units for the FZ fill track, keeping the same storm/day ratio.
        const FILL:f32=0.825824/(1.30*(0.32*0.2126+0.38*0.7152+0.32*0.0722));
        const HEMI:f32=0.30844847/(1.30*(0.23*0.2126+0.23*0.7152+0.20*0.0722));
        for i in 0..8 {
            let gain=match i%4 {1=>FILL,2|3=>HEMI,_=>1.};
            set(data+OFFSETS[i],terrain[i].map(|v|v*gain));
        }
        let mut mask=1;
        // LightBase::mColor = +80 (922C80), hemi reverse = +960 (929034).
        let lanes=[
            (list.cached(1),0),(list.cached(2),1),(list.cached(3),2),
            (list.named(0x21213dc,c"EM01-InfiniteLight"),0),
            (list.named(0x21213dc,c"EM02-InfiniteLight"),1),
            (list.cached(5),2),
            (list.named(0x21213dc,c"s2-InfiniteLight"),0),
            (list.named(0x21213fc,c"AmbientLight"),2),
        ];
        for (i,(node,channel)) in lanes.into_iter().enumerate() {
            if let Some(p)=node {
                let actor=i<6;
                let rgb=if actor {colors[channel]} else {terrain[channel]};
                if actor && channel==2 {
                    // The terrain already bakes PAC[3] into its vertices. For PL/EM only,
                    // project its +Y/-Y lobes into GU's two hemispheres (same 12/255
                    // coefficient as the stage approximation). No extra sun or bloom.
                    let probe=|face:[f32;3]|-> [f32;3] {
                        core::array::from_fn(|k|rgb[k]+face[k]*(12./(255.*255.)))
                    };
                    set(p+80,probe([67.91119,68.85028,67.06482]));
                    set(p+960,probe([121.39526,112.32593,106.57092]));
                } else {
                    let gain=if actor {ACTOR_TO_STAGE} else if channel==2 {HEMI} else {1.};
                    set(p+80,rgb.map(|v|v*gain));
                }
                mask|=2<<i;
            }
        }
        // GU 975064 / 975758 / 97652C. Same light direction as the
        // s2 receiver and PL01. Do not retain the light across area loads.
        if let Some(p)=list.named(0x2121d5c,c"StableShadow") {
            let to_sun:[f32;3]=[0.34815531969070435, 0.8703882694244385, 0.34815531969070435];
            set(p+352,to_sun);
            // mSmoothCascade, read as u8 by 97652C.
            if *((p+376) as *const u8)==0 { *((p+376) as *mut u8)=1; }
            mask|=2048;
        }
        if let Some(p)=list.named(0x2120ad4,c"BloomFilter") {
            let [threshold,r,g,b]=lerp(BLOOM,DARK_BLOOM,t);
            set(p+116,[threshold]);
            set(p+96,[r,g,b]);
            mask|=512;
        }
        if let Some(p)=list.named(0x2120a94,c"ColorCorrectFilter") {
            // Native tone texture created by 8C6A7C. 8C7058 rebuilds it from the R/G/B keys.
            if ((p+2144) as *const u32).read_unaligned()!=0 {
                let v=tone(t);
                for offset in [1936,2000,2064] {set(p+offset,v);}
                mask|=1024;
            }
        }
        mask
    }
}

pub fn tick(area:u8,dt:f32) {
    let (colors,t,event,flash,storm)=TRACK.with(|s| {
        if s.event!=0 {s.age=(s.age+dt).min(1010.);}
        let restore=if s.event==3 {s.sky_origin*(1.-(s.age/360.).min(1.))}else{1.};
        (sample(s.event,s.age,s.origin),sky_progress(s),s.event,pulse(s.event,s.age),restore)
    });
    if area!=1 || !in_arena() {return;}
    let text=forge::mem::text_addr();
    let stage=unsafe{((text+0x18977a0) as *const u32).read_unaligned()};
    if stage==0 {return;}
    let sdl=unsafe{((stage+340) as *const u32).read_unaligned()};
    if sdl==0 {return;}
    let list=List{text,stage,sdl};
    let mask=unsafe{apply(&list,colors,t,flash,storm)};
    // At most one endpoint sample after the transition. Read only live, typed
    // light nodes, never retain pointers or log from the render/update callback.
    if dt>0. && event==1 && t>=1. && flash==0. && mask==4095 && TRACK.with(|s|!s.storm_sampled)
        && let (Some(data),Some(pl),Some(em),Some(ambient))=
            (list.cached(0),list.cached(3),list.cached(5),list.named(0x21213fc,c"AmbientLight")) {
        let y=|p:u32| {
            let [r,g,b]=unsafe{(p as *const [f32;3]).read_unaligned()};
            ((0.2126*r+0.7152*g+0.0722*b)*1000.+0.5) as i32
        };
        TRACK.with(|s|s.storm_sampled=true);
        forge::log::prelude::info!("em240 storm end Yx1000 key={} fill={} ambient={} PLrev={} EMrev={}",
            y(data+OFFSETS[0]),y(data+OFFSETS[1]),y(ambient+80),y(pl+960),y(em+960));
    }
    // A single binding summary per event, only on the monster update, never the draw callback.
    if dt>0. && TRACK.with(|s| {
        if s.reported==0 || (mask==4095 && s.reported!=4096) {
            s.reported=mask+1;
            true
        } else {false}
    }) {
        forge::log::prelude::info!("em240 st439 HD event={} bindings={:03x}/fff",event,mask);
    }
}
