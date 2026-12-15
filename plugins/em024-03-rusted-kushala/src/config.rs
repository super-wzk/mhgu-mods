/// All-02 binding inherited from HC84-Test-002. GU 0x18 and Nef 0x218 remain separate.
/// Zero disables registration. Keep the full execution path in an unbound NRO.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Binding {
    pub species: u16,
    pub every: u16,
    pub quest: u32,
}
#[used]
pub static HC84_BINDING: Binding = Binding {
    species: 0x318,
    every: 1,
    quest: 11024084,
};
pub fn get() -> Binding {
    unsafe { core::ptr::read_volatile(&HC84_BINDING) }
}
