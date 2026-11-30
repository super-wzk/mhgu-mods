//! GU stagger rows grouped for Frontier dragon energy. A nibble of F is unused.
//! The low nibble is native stagger part zero. See the anatomical audit in the README.
pub fn large_groups(kind: u16) -> Option<u32> {
    Some(match kind {
        // Rathian, Gold Rathian, Dreadqueen Rathian, Rathalos, Silver Rathalos, Dreadking Rathalos, Khezu, Diablos, Bloodbath Diablos
        0x1 | 0x201 | 0x401 | 0x2 | 0x202 | 0x402 | 0x3 | 0x7 | 0x407 => 0x7550_0000,
        // Basarios, Gravios
        0x4 | 0x5 => 0x7050_0000,
        // Yian Kut-Ku, Gypceros, Plesioth, Cephadrome, Yian Garuga, Deadeye Yian Garuga, Lavasioth, Alatreon
        0x8 | 0x9 | 0xa | 0x11 | 0x12 | 0x412 | 0x24 | 0x32 => 0x7000_0055,
        // Kirin
        0xb => 0xffff_f000,
        // Lao-Shan Lung
        0xc => 0x1117_1110,
        // Fatalis, Crimson Fatalis, Old Fatalis
        0xd | 0x10d | 0x20d => 0x7044_0000,
        // Velocidrome, Gendrome, Iodrome
        0xe | 0xf | 0x10 => 0xffff_ff00,
        // Daimyo Hermitaur, Stonefist Hermitaur, Shogun Ceanataur, Rustrazor Ceanataur
        0x13 | 0x413 | 0x14 | 0x414 => 0x5555_5550,
        // Blangonga, Rajang, Furious Rajang, Congalala
        0x16 | 0x17 | 0x517 | 0x15 => 0xf114_1110,
        // Kushala Daora, Teostra
        0x18 | 0x1b => 0xff11_1210,
        // Chameleos, Amatsu
        0x19 | 0x3a => 0x1611_1110,
        // Bulldrome
        0x1e => 0xffff_fff0,
        // Tigrex, Grimclaw Tigrex, Akantor
        0x20 | 0x420 | 0x21 => 0x1111_3110,
        // Giadrome
        0x22 => 0xffff_ff05,
        // Nargacuga, Silverwind Nargacuga
        0x25 | 0x425 => 0x1111_7110,
        // Ukanlos, Najarala
        0x26 | 0x44 => 0x0000_7005,
        // Deviljho, Savage Deviljho, Brachydios, Raging Brachydios
        0x2b | 0x52b | 0x3f | 0x53f => 0xf611_1110,
        // Uragaan, Crystalbeard Uragaan
        0x2d | 0x42d => 0xf611_1100,
        // Lagiacrus
        0x2e => 0xf700_0055,
        // Royal Ludroth, Malfestio, Barroth, Nightcloak Malfestio
        0x2f | 0x4f | 0x2c | 0x44f => 0xff70_0005,
        // Agnaktor
        0x31 => 0x7000_0005,
        // Duramboros, Tetsucabra, Drilltusk Tetsucabra, Astalos, Boltreaver Astalos
        0x37 | 0x42 | 0x442 | 0x51 | 0x451 => 0x7700_0005,
        // Nibelsnarf
        0x38 => 0x5500_0005,
        // Zinogre, Thunderlord Zinogre, Barioth
        0x39 | 0x439 | 0x2a => 0x7111_1110,
        // Arzuros, Redhelm Arzuros, Lagombi, Snowbaron Lagombi
        0x3c | 0x43c | 0x3d | 0x43d => 0xfff0_0005,
        // Volvidon
        0x3e => 0xff00_0000,
        // Kecha Wacha
        0x41 => 0xff70_f005,
        // Zamtrios, Valstrax
        0x43 | 0x56 => 0x0700_0005,
        // Seltas Queen
        0x45 => 0x7500_0000,
        // Nerscylla
        0x46 => 0xf000_00f5,
        // Gore Magala, Chaotic Gore Magala
        0x47 | 0x547 => 0x0722_2220,
        // Shagaru Magala
        0x48 => 0xf722_2220,
        // Seltas
        0x4c => 0xffff_f005,
        // Seregios
        0x4d => 0x6011_1101,
        // Glavenus, Hellblade Glavenus
        0x50 | 0x450 => 0xf700_0005,
        // Mizutsune, Soulseer Mizutsune
        0x52 | 0x452 => 0x0070_0005,
        // Gammoth, Elderfrost Gammoth
        0x53 | 0x453 => 0x0700_0055,
        // Nakarkos
        0x54 => 0x0500_0055,
        // Great Maccao
        0x55 => 0xffff_f705,
        // Ahtal-Neset
        0x57 => 0xf750_0ff0,
        // Ahtal-Ka
        0x58 => 0xf000_0570,
        _ => return None,
    })
}
