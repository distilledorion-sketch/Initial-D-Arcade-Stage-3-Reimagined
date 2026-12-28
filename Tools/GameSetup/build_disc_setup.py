"""Build the offline installer from the same finished ZIP accepted by the game updater."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
STEPS = """INSTALL INITIAL D ARCADE STAGE 3 REIMAGINED

1. Extract this whole ZIP to a folder of its own (not into the game's folder).
2. Open "Install Initial D Arcade Stage 3 Reimagined.exe".
3. Choose where the game goes: any folder for a new game, or your existing
   game folder to update it. Your saves and settings are kept.
4. Choose your disc files when asked. All questions come at the start:
   - Arcade Stage 3, one of these pairs:
       English:        GDS-0033 .chd with 317-0384-COM.pic (or initdv3e.zip)
       Japanese Rev C: GDS-0032C .chd with 317-0379-jpn.pic (or initdv3j.zip)
   - Optional: your Special Stage disc (PlayStation 2) for Story mode and
     four extra roads. You can also add it later.
5. Leave the setup window open. It shows every step, how far along it is and
   about how long is left. The game's files are made from your own discs, which
   takes several minutes, only once. After that the game starts right away.

You can use your PC meanwhile. Nothing is downloaded.
"""


def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def build(core, output):
    version = (HERE / "package-version.txt").read_text().strip()
    short_version = version.replace("-community-replays.", ".")
    name = f"Initial-D-Arcade-Stage-3-Reimagined-{short_version}-Windows-x64.zip"
    if core.name != name or output.exists():
        raise ValueError("Use the versioned Windows game package and a new setup ZIP.")
    helper = ROOT / "Assets/Resources/UpdateInstaller.exe.bytes"
    with zipfile.ZipFile(core) as package:
        if package.read("InitialDUnity_Data/GameSetup/package-version.txt").decode().strip() != version:
            raise ValueError("Setup and player package versions differ.")
    with tempfile.TemporaryDirectory(dir=output.parent) as temporary:
        work = Path(temporary)
        identity = work / "PackageIdentity.cs"
        identity.write_text('internal static class PackageIdentity {\n' + "".join(
            f'public const string {key} = "{value}";\n'
            for key, value in (("Name", name), ("Version", version), ("Sha", digest(core)),
                               ("HelperSha", digest(helper)))) + "}\n")
        setup = work / "Install Initial D Arcade Stage 3 Reimagined.exe"
        compiler = Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
        subprocess.run([compiler, "/nologo", "/target:winexe", "/win32icon:" + str(HERE / "Reimagined.ico"), "/optimize+", "/out:" + str(setup),
                        "/r:System.Windows.Forms.dll", "/r:System.IO.Compression.dll",
                        "/r:System.IO.Compression.FileSystem.dll", identity, HERE / "StandaloneInstall.cs", HERE / "SetupWindow.cs",
                        ROOT / "Assets/Scripts/Idas3UpdateStaging.cs", ROOT / "Assets/Scripts/Idas3UpdatePaths.cs"],
                       check=True)
        with zipfile.ZipFile(work / "setup.zip", "x", zipfile.ZIP_DEFLATED) as package:
            package.write(core, name, compress_type=zipfile.ZIP_STORED)
            package.write(helper, "UpdateInstaller.exe")
            package.write(setup, setup.name)
            package.writestr(setup.name + ".config", '<configuration><runtime><AppContextSwitchOverrides value="Switch.System.IO.UseLegacyPathHandling=false;Switch.System.IO.BlockLongPaths=false"/></runtime></configuration>')
            package.writestr("Install Initial D.cmd", '@echo off\r\n"%~dp0Install Initial D Arcade Stage 3 Reimagined.exe" %*\r\n')
            package.writestr("README.txt", STEPS.replace("\n", "\r\n"))
        with zipfile.ZipFile(work / "setup.zip") as package:
            if package.testzip():
                raise ValueError("Setup archive verification failed.")
        (work / "setup.zip").rename(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("core", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.core.resolve(), args.output.resolve())
