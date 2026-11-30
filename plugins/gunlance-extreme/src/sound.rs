use mhfz_sdk::sound::Clock;
use mhgu_sdk::weapon::style::{
    feedback::PadBank,
    sound::{Bank, ContactSound, contact},
};

static BANKS: [Bank; 5] = [
    Bank::new(c"sound\\se\\pl\\frontier_gl\\blade"),
    Bank::new(c"sound\\se\\pl\\frontier_gl\\common"),
    Bank::new(c"sound\\se\\pl\\frontier_gl\\weapon"),
    Bank::new(cr"sound\se\pl\frontier_gl\voice_m"),
    Bank::new(cr"sound\se\pl\frontier_gl\voice_f"),
];
pub(crate) static PAD: PadBank = PadBank::new(c"sound\\se\\pl\\frontier_gl\\feedback");

const TRACKS: &[u8] = include_bytes!("../target/assets/frontier_gl_sound.flse");

pub(super) unsafe fn ignition(actor: u32) {
    // FZ 81FC9E0A: effect 41/0 uses common cue 101 for player weapon 9.
    unsafe { BANKS[1].play(actor, 101) };
}

pub(super) unsafe fn first_chamber(actor: u32) {
    // FZ 812031BA requests the weapon's chamber sound on insertion.
    unsafe { BANKS[2].play(actor, 12) };
}

pub(super) unsafe fn full_burst(actor: u32) {
    // FZ 81203B46 plays once per simultaneous group or sequential shot.
    unsafe { BANKS[2].play(actor, 13) };
}

pub(super) unsafe fn preload() {
    unsafe { PAD.preload() };
    for bank in &BANKS {
        unsafe { bank.preload() };
    }
}

pub(super) unsafe fn update(
    clock: &mut Clock,
    actor: u32,
    clip: Option<u16>,
    frame: f32,
    first: Option<f32>,
) {
    unsafe {
        clock.update_with(TRACKS, clip, frame, first, |bank, cue| match bank {
            3 => contact(actor, ContactSound::Footstep(cue)),
            4 => match cue {
                0 => contact(actor, ContactSound::Armour),
                3 => contact(actor, ContactSound::ArmArmour),
                4 => contact(actor, ContactSound::WaistArmour),
                _ => {}
            },
            2 if cue >= 32 => {
                let equipment: u32 = crate::read(actor, 5060);
                let female = equipment != 0 && crate::read::<u8>(equipment, 1240) == 1;
                BANKS[3 + usize::from(female)].play(actor, cue);
            }
            0..=2 => BANKS[usize::from(bank)].play(actor, cue),
            _ => {}
        });
    }
}
