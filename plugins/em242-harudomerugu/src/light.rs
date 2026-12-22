use mhgu_sdk::scene::Scene;
fn tone(curve:[f32;6])->[f32;16] {
    let [_,a,x,b,_,c]=curve;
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
struct List { text:u32, sdl:u32 }
impl List {
    fn live(&self,p:u32)->Option<u32> {
        (p!=0 && matches!(unsafe{((p+12) as *const u32).read_unaligned()}&7,1|2)).then_some(p)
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

const KEYS:[([f32;6],[f32;2],f32,[f32;4]);4]=[
([0.0, 1.0, 0.6399999856948853, 1.059999942779541, 1.0, 1.0],[0.0, 75000.0],1.0,[0.07999999821186066, 0.05000000074505806, 0.07999999821186066, 0.10000000149011612]),
([0.0, 1.0, 0.6399999856948853, 1.059999942779541, 1.0, 1.0],[1.0, 50000.0],1.0,[0.07999999821186066, 0.09000000357627869, 0.11999999731779099, 0.14000000059604645]),
([0.0, 1.0057129859924316, 0.5709540247917175, 1.059999942779541, 1.0, 1.0],[1.0, 40000.0],2.700000047683716,[0.07999999821186066, 0.05000000074505806, 0.07999999821186066, 0.10000000149011612]),
([0.0, 1.0, 0.5652980208396912, 1.0476160049438477, 1.0, 1.0],[0.0, 14200.0],2.700000047683716,[0.07999999821186066, 0.05000000074505806, 0.07999999821186066, 0.10000000149011612]),
];
pub fn apply() {
    if !mhgu_sdk::service::on_game_thread(){return;}
    let Some(Scene::Quest(q))=Scene::current() else{return};
    if q.number()!=11023367 || q.map_id().0!=76 || q.is_night(){return;}
    let area=q.area();
    let Some(&(curve,range,density,glow))=KEYS.get(area as usize) else{return};
    let text=forge::mem::text_addr();
    unsafe {
        let stage=((text+0x18977a0) as *const u32).read_unaligned();
        if stage==0{return;}
        let sdl=((stage+340) as *const u32).read_unaligned();
        if sdl==0{return;}
        let list=List{text,sdl};
        let Some(fog)=list.named(0x2120ec4,c"ColorFog") else{return;};
        if ((fog+392) as *const [f32;2]).read_unaligned()!=range ||
           ((fog+404) as *const f32).read_unaligned()!=density {return;}
        if let Some(p)=list.named(0x2120ad4,c"BloomFilter") {
            set(p+116,[glow[0]]);
            set(p+96,[glow[1],glow[2],glow[3]]);
        }
        if let Some(p)=list.named(0x2120a94,c"ColorCorrectFilter") {
            if ((p+2144) as *const u32).read_unaligned()!=0 {
                let v=tone(curve);
                for offset in [1936,2000,2064] { set(p+offset,v); }
            }
        }
    }
}
