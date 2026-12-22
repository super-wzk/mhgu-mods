"""Backport cd97b5099565 to the private 906780c Frontier renderer."""
from pathlib import Path
import shutil


def prepare_renderer():
    here = Path(__file__).resolve().parent
    src = here.parents[1] / 'crates/mhfz-sdk'
    target = here / 'local-mhfz-sdk'
    assert target.resolve() == target and not target.is_junction()
    model = Path('src/effects/model.rs')
    code = (src / model).read_text(encoding='utf8')
    # Keep the shared provider and the pre-lighting FZF layout. Only
    # the soft-particle fallback needs blend, to split the original alpha.
    start = code.index('        if !matches(params) {', code.index('fn frontier_model_packet('))
    end = code.index('        let mut matrix:', start)
    assert '(7 * u16::from(channel) + 5) / 10' in code[start:end]
    code = code[:start] + """        if !matches(params) || read::<[u8; 3]>(params, 136) != *b"FZF" {
            return submit(&args);
        }
""" + code[end:]
    code = code.replace('if !main_pass {', 'if read::<u32>(context, 360) & 0x2080000 != 0 {')
    code = code.replace('let alpha = color >> 24;', """let color: u32 = read(args.color, 0);
        let alpha = color >> 24;""")
    code = code.replace('let [near_alpha, far_alpha] =', """let blend = read::<u16>(args.particle, 0) >> 5;
        let [near_alpha, far_alpha] =""")
    assert code.count('let blend =') == 1 and 'main_pass' not in code
    code += """
/// Only queried synchronously on the serialized Forge registration thread.
pub fn local_provider() -> bool {
    unsafe { GAME_TEXT != 0 }
}
"""
    manifest = (src / 'Cargo.toml').read_text(encoding='utf8')
    manifest = manifest.replace('"../mhgu-sdk"', '"../../../crates/mhgu-sdk"')
    shutil.copytree(src / 'src', target / 'src', dirs_exist_ok=True)
    (target / 'Cargo.toml').write_text(manifest, encoding='utf8')
    (target / model).write_text(code, encoding='utf8')


if __name__ == '__main__':
    prepare_renderer()
