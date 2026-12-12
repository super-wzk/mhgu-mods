"""Check optional monster and map selection without game data."""

from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import package_release as release


class ReleaseSelection(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.multiple(release, PLUGINS=root / "plugins", RELEASE_DIR=root / "mods"))
        self.overlay(release.SDK)
        for name in release.WEAPONS:
            self.overlay(f"{name}-extreme")

    def overlay(self, name):
        crate = "mhgu-sdk-runtime" if name == release.SDK else name
        native = release.PLUGINS / crate / "dist" / name / "romfs/nativeNX"
        (native / "plugins").mkdir(parents=True)
        nro = name if name == release.SDK else name.replace("-", "_")
        (native / "plugins" / f"{nro}.nro").touch()
        return native

    def howling_overlay(self):
        monster = self.overlay(release.HOWLING_ZINOGRE)
        manifest = monster / "table/quest/howling_zinogre.json"
        manifest.parent.mkdir(parents=True)
        manifest.write_text('[{"quest_id":11000001,"required_map":70}]')
        return monster

    def test_howling_keeps_quest_dependency_without_a_map_build(self):
        monster = self.howling_overlay()
        output = release.package(include_howling_zinogre=True)
        manifest = Path("table/quest/howling_zinogre.json")
        packed = output / release.MONSTERS_FOLDER / "romfs/nativeNX" / manifest
        self.assertEqual(packed.read_bytes(), (monster / manifest).read_bytes())
        self.assertFalse((output / release.MAPS_FOLDER).exists())
        with self.assertRaisesRegex(ValueError, "Build frontier-maps"):
            release.package(include_howling_zinogre=True, include_frontier_maps=True)

    def test_rejects_legacy_bundled_map(self):
        stage = self.howling_overlay() / "loc/arc/stage/map_com/m70.arc"
        stage.parent.mkdir(parents=True)
        stage.touch()
        with self.assertRaisesRegex(ValueError, "bundled map"):
            release.package(include_howling_zinogre=True)

    def test_independent_monster_and_map_packages(self):
        self.howling_overlay()
        stage = self.overlay(release.FRONTIER_MAPS) / "loc/arc/stage/map_com/m70.arc"
        stage.parent.mkdir(parents=True)
        stage.touch()
        for howling, frontier_maps in ((True, True), (True, False), (False, True), (False, False)):
            with self.subTest(howling=howling, maps=frontier_maps):
                output = release.package(
                    include_howling_zinogre=howling, include_frontier_maps=frontier_maps,
                )
                self.assertEqual((output / release.MONSTERS_FOLDER).is_dir(), howling)
                self.assertEqual((output / release.MAPS_FOLDER).is_dir(), frontier_maps)


if __name__ == "__main__":
    unittest.main()
