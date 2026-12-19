"""Windows entry-point checks with isolated profiles and a silent stand-in for Unity."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from build_portable_launcher import build


@unittest.skipUnless(os.name == "nt", "Windows launcher")
class PortableStartupTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name) / "portable game"
        self.data = self.root / "InitialDUnity_Data"
        self.setup = self.data / "GameSetup"
        self.cache = self.data / "StreamingAssets/IDAS3"
        self.user = self.root / "UserData"
        for d in (self.setup / "python", self.cache, self.root / "rom", self.user):
            d.mkdir(parents=True)
        self.launcher = self.root / "InitialDUnity.exe"
        build(self.launcher)
        shutil.copyfile(sys.executable, self.setup / "python/python.exe")
        self.env = dict(os.environ, PYTHONHOME=sys.base_prefix,
                        PATH=sys.base_prefix + os.pathsep + os.environ["PATH"])
        self.env.pop("IDAS3_RENAMED_LAUNCH_ARGS", None)

    def run_launcher(self, *args, succeeds=True):
        process = subprocess.run([self.launcher, *args, "-idas3-test-silent"], cwd=self.root,
                                 env=self.env, timeout=30, creationflags=subprocess.CREATE_NO_WINDOW)
        error = self.user / "Logs/Launcher-error.txt"
        self.assertEqual(process.returncode == 0, succeeds, error.read_text() if error.exists() else None)

    def test_upgrade_then_direct_play_without_migration_or_python(self):
        legacy = self.user / "userdata/saves/slot_1/save.txt"
        legacy.parent.mkdir(parents=True)
        legacy.write_bytes(b"previous card")
        (self.cache / "disc-source.txt").write_text("rom/gds-0033.chd")
        (self.cache / "disc-receipt.json").write_text("{}")
        (self.root / "rom/gds-0033.chd").touch()
        (self.setup / "package-version.txt").write_text("fixture")
        plugin = self.data / "Plugins/x86_64/Idas3Unity.dll"
        plugin.parent.mkdir(parents=True)
        plugin.write_bytes(b"game library")
        (self.setup / "native-recipe.json").write_text(json.dumps({"library": hashlib.sha256(plugin.read_bytes()).hexdigest()}))
        (self.setup / "disc_portable.py").write_text("import sys\nassert sys.argv[1:] == ['runtime']\n")
        (self.setup / "disc_setup.py").write_text("import sys\nassert sys.argv[1] in ('--base-region', '--activate')\n"
                                                  "if sys.argv[1] == '--base-region': print('gds-0033')\n")
        for f in ("UnityPlayer.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll"):
            (self.root / f).touch()
        probe = self.root / "Probe.cs"
        probe.write_text('class Probe { static void Main(string[] args) { System.IO.File.WriteAllLines("probe.txt",args); } }')
        compiler = Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
        subprocess.run([compiler, "/nologo", "/target:winexe", "/out:" + str(self.root / "InitialDUnity.bin"), probe], check=True)
        self.run_launcher("--setup-only")
        (self.setup / "python/python.exe").unlink()
        self.run_launcher("-nosound", "a quoted \"argument\" ending in \\")
        self.assertEqual((self.root / "probe.txt").read_text().splitlines()[:2], ["-nosound", "a quoted \"argument\" ending in \\"])
        self.assertEqual(legacy.read_bytes(), b"previous card")
        for name in ("migration-v1.json", "disc-upgrade-v1.json", "save-recovery-v2.json", "userdata-unity-scene"):
            self.assertFalse((self.user / name).exists(), name)
        self.assertNotIn("-force-gfx-direct", (self.root / "probe.txt").read_text().splitlines())
        settings = self.user / "userdata-unity-scene/game-options.json"
        settings.parent.mkdir()
        profile = dict(version=1, displayMode=2, vSync=True, frameRateLimit=120)
        for override, args, expected in [
            ({}, [], True), ({"displayMode": 1}, [], False), ({"displayMode": 0}, [], False),
            ({"frameRateLimit": 60}, [], False), ({"vSync": False}, [], False),
            ({}, ["-force-gfx-mt"], False), ({}, ["-screen-fullscreen", "0"], False),
            ({}, ["-force-d3d12"], False), ({}, ["-force-gfx-direct"], True),
            ({}, ["-idas3-no-display-waits"], True), ({}, ["-nographics"], False),
            ({}, ["-window-mode", "borderless"], False),
        ]:
            with self.subTest(override=override, args=args):
                settings.write_text(json.dumps({**profile, **override}))
                self.run_launcher("-nosound", *args)
                actual = (self.root / "probe.txt").read_text().splitlines()
                self.assertEqual(actual.count("-force-gfx-direct"), int(expected))
                if "-idas3-no-display-waits" in args:
                    self.assertIn("-idas3-no-display-waits", actual)
                    self.assertEqual(actual[actual.index("-screen-fullscreen") + 1], "1")
                    self.assertEqual(actual[actual.index("-window-mode") + 1], "borderless")
                self.assertEqual(json.loads(settings.read_text()), {**profile, **override})
        plugin.write_bytes(b"damaged")
        self.run_launcher("-nosound", succeeds=False)
        self.assertEqual(plugin.read_bytes(), b"damaged")

    def test_manual_recovery_of_legacy_only_installation(self):
        for name in ("disc_portable.py", "save_recovery.py"):
            shutil.copyfile(Path(__file__).with_name(name), self.setup / name)
        old = self.root.parent / "Previous game"
        (old / "InitialDUnity_Data").mkdir(parents=True)
        (old / "InitialDUnity_Data/app.info").write_text("Chris\nInitial D Unity\n")
        source = old / "UserData/userdata/saves/slot_1/save.txt"
        source.parent.mkdir(parents=True)
        source.write_bytes(b"previous card")
        self.run_launcher("--recover-saves", str(old))
        target = self.user / "userdata-unity-scene/saves/slot_1/save.txt"
        self.assertEqual(target.read_bytes(), source.read_bytes())
        self.assertTrue(source.exists())
