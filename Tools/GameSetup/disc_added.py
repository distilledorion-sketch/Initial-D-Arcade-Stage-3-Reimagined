"""Makes the added features' files from the player's own discs. The launcher runs it after disc_setup.py.

    disc_added.py reflections --chd DISC --security PIC     Reflections and car shadows, from either Arcade Stage 3 disc.
    disc_added.py find-story                                Prints the Special Stage image in rom, or returns 3.
    disc_added.py story --image DISC                        Story mode and its four roads, from an Initial D Special Stage
                                                            disc image. Maps that are already installed are left alone.

Everything is written beside the target first and moved into place whole. Returns 0 when the files are ready.
"""
import argparse
import concurrent.futures
import contextlib
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import threading

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
ADDED = ROOT / "InitialDUnity_Data/StreamingAssets/ArcadeAccuracy"
STORY = HERE / "special_stage"
MAPS = ROOT / "Mods/Maps"
RECEIPT = "receipt.json"
REFLECTIONS = 1  # Raise either when the same disc would give other files.
PROGRAM = "SLPM_652.68"
BELOW_NORMAL = 0x4000
DAY = ("y_eff_env_ez", "y_eff_env_nm", "h_eff_env_hd", "y_eff_env_df", "y_eff_env_vd", "s_uh_env", "h_eff_env_sy", "k_eff_env_tu", "y_eff_env_df")
WALLS = ("k_ez1_path_env", "s_nm1_path_env", "h_hd1_path_env", "k_df1_path_env", "s_vh1_path_env%d", "s_uh1_path_env", "n_sy1_path_env", "k_tu1_path_env", "k_df1_path_env")
# In the order of the game's own car table.
SHADOWS = ("toy_ae86t toy_ae86l toy_ae85l toy_sw20 toy_zzw30 toy_sxe10 toy_st205 nis_bnr32 nis_bnr34 nis_s13k nis_s14q nis_s14 nis_s15 "
           "nis_rps13 nis_rps13k hon_ek9 hon_eg6 hon_dc2 hon_ap1 mit_ce9a mit_cn9a mit_ct9a maz_fd3s maz_fd3sa maz_fc3s maz_na6c maz_nb8c "
           "sub_gc8s6 sub_gdb sub_gc8s5 suz_ea11r nis_er34 mit_cp9a mit_cp9at maz_se3p").split()


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def receipt(folder, kind):
    try:
        found = json.loads((folder / RECEIPT).read_text(encoding="utf-8"))
        return found if found.get("format") == kind and all((folder / n).stat().st_size == size for n, size in found["files"].items()) else None
    except (OSError, ValueError, KeyError, AttributeError, TypeError):
        return None


def publish(made, folder, kind, source):
    """Moves a finished folder into place. An interrupted move is finished or undone by the next run."""
    from disc_portable import plain
    files = {p.name: p.stat().st_size for p in sorted(made.iterdir())}
    (made / RECEIPT).write_text(json.dumps({"format": kind, "source": source, "files": files}), encoding="utf-8")
    plain(folder)
    old = plain(folder.with_name(folder.name + ".old"))
    if old.exists():
        shutil.rmtree(old)  # Always one of ours: this function is the only one to make it.
    if folder.exists():
        os.replace(folder, old)
    try:
        os.replace(made, folder)
    except OSError:
        if old.exists() and not folder.exists():
            os.replace(old, folder)
        raise
    shutil.rmtree(old, ignore_errors=True)


def from_extracted(private, chd):
    """disc_setup.py calls this while it has the disc open, which saves reading it a second time."""
    if receipt(ADDED / "reflections", REFLECTIONS):
        return
    try:
        make_reflections(private / "driveA/HOSTFS", chd)
    except Exception as error:  # Never a reason to stop the installation: the launcher tries once more by itself.
        print(f"Reflections are left for later: {error}", flush=True)


def reflections(chd, security):
    if receipt(ADDED / "reflections", REFLECTIONS):
        return 0
    if not security.is_file():
        return 3
    from disc_setup import extract_original
    ADDED.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ADDED, prefix=".making-") as work:
        work = Path(work)
        with (work / "extraction.log").open("w") as log:
            make_reflections(extract_original(chd, security, work, HERE / "tools", log, expand_assets=True) / "driveA/HOSTFS", chd)
    return 0


def make_reflections(host, chd):
    sys.path.insert(0, str(HERE / "converters"))
    from extract_original_models import parse_model
    folder = ADDED / "reflections"
    ADDED.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ADDED, prefix=".making-") as work:
        made = Path(work) / "made"
        made.mkdir()
        for course in range(9):
            for night in (0, 1):
                walls = (host / "env" / ((WALLS[course] % night if "%" in WALLS[course] else WALLS[course]) + ".bin")).read_bytes()
                out = b"ID3REF1\0" + struct.pack("<I", len(walls) // 4) + walls
                for side in "tblr":
                    strips = (host / f"envtex/{DAY[course]}_{'n' if night or course == 4 else 'd'}_{side}.bin").read_bytes()
                    if not strips or len(strips) % 4096:
                        raise ValueError("The disc's reflection pictures are not in the expected form.")
                    out += struct.pack("<I", len(strips) // 4096) + strips
                (made / f"course_{course}_{'night' if night else 'day'}.bin").write_bytes(out)
        out = b"ID3SDW1\0" + struct.pack("<I", len(SHADOWS))
        for name in SHADOWS:
            chunks = parse_model(host / "model/shadow" / ("sdw" + name))[1]
            points = [batch["vertices"][i][1:4] for batch in chunks[1]["batches"] for i in batch["indices"]]
            out += struct.pack("<I", len(points)) + b"".join(struct.pack("<3f", *p) for p in points)
        (made / "car_shadows.bin").write_bytes(out)
        publish(made, folder, REFLECTIONS, digest(chd))
    print("Made the reflections and car shadows.", flush=True)


def candidate(path):
    """Could be the Special Stage disc. The arcade's own discs are as large, but are GD-ROMs."""
    if path.name.lower().startswith("gds-") or path.stat().st_size < 1_000_000:
        return False
    if path.suffix.lower() != ".chd":
        from ss_disc import Disc, DiscError
        try:
            with Disc(path) as opened:
                return PROGRAM in opened.files
        except (DiscError, OSError, ValueError, struct.error, IndexError):
            return False
    with path.open("rb") as source:
        head = source.read(56)
        if len(head) < 56 or head[:8] != b"MComprHD" or struct.unpack_from(">I", head, 12)[0] != 5:
            return False
        size, _, metadata = struct.unpack_from(">QQQ", head, 32)
        source.seek(metadata)
        return size > 1_000_000_000 and source.read(4) not in (b"CHGD", b"CHGT")


def find_story():
    """Where the player put the disc. Whether a CHD is the right game is only known once it is opened."""
    folder = ROOT / "rom"
    for path in sorted(folder.iterdir()) if folder.is_dir() else ():
        if path.suffix.lower() in (".chd", ".iso", ".bin") and path.is_file() and candidate(path):
            return path
    return None


def run(command, message):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, encoding="utf-8", errors="replace", creationflags=BELOW_NORMAL)
    if done.returncode:
        raise ValueError(message + "\n" + (done.stderr.strip() or done.stdout.strip()).splitlines()[-1:][0] if (done.stderr or done.stdout).strip() else message)
    return done.stdout


@contextlib.contextmanager
def watched(disc, image):
    """Says how far the disc image is while it is written: the longest part without anything else to show."""
    with image.open("rb") as source:
        full, = struct.unpack(">Q", source.read(40)[32:])
    ended = threading.Event()
    def look():
        shown = 0
        while not ended.wait(0.5):
            size = disc.stat().st_size if disc.exists() else 0
            while shown < 95 and size * 100 >= full * (shown + 5):
                shown += 5
                print(f"Read {shown} percent of the disc image", flush=True)
    looking = threading.Thread(target=look)
    looking.start()
    try:
        yield
    finally:
        ended.set()
        looking.join()


def one_mission(image, work, number):
    raw = work / f"raw-{number:02d}"
    raw.mkdir()
    run([sys.executable, "-B", "-X", "utf8", STORY / "ss_story.py", "--image", image, "--output", raw, "--only", number], f"Mission {number + 1} could not be made from this disc.")
    pack(raw, work / "made")


def pack(raw, made):
    """The game's own lossless picture compression, as the disc player's other pictures have it."""
    for path in raw.iterdir():
        shutil.copyfile(path, made / path.name)
    run([HERE / "tools/pack_native_assets.exe", raw, made], "The pictures could not be compressed.")
    shutil.rmtree(raw)


def missing_roads():
    """Those of the disc's four roads without a map folder. Whatever is in an existing folder is the player's."""
    from ss_roads import ROADS
    # The game looks in StreamingAssets too, where earlier releases kept them.
    return [name for name in ROADS if not (MAPS / name).exists() and not (ADDED.parent / name).exists()]


def one_road(image, work, name):
    from disc_portable import plain
    made = work / "roads" / name
    run([sys.executable, "-B", "-X", "utf8", STORY / "ss_roads.py", "--image", image, "--road", name, "--output", made], f"The road {name} could not be made from this disc.")
    target = plain(MAPS / name)
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        os.replace(made, target)


def story(image):
    sys.path.insert(0, str(STORY))
    import ss_story
    folder = ADDED / "story"
    done, roads = receipt(folder, ss_story.FORMAT), missing_roads()
    if done and not roads:
        return 0
    if not image.is_file() or not candidate(image):
        raise ValueError("Choose the disc image of Initial D Special Stage (PlayStation 2): a .chd, .iso or .bin file.")
    ADDED.mkdir(parents=True, exist_ok=True)
    packed = image.suffix.lower() == ".chd"
    needed = 1_500_000_000 + (3_000_000_000 if packed else 0)
    if shutil.disk_usage(ADDED).free < needed:
        raise ValueError(f"Making Story mode needs {needed / 1e9:.1f} GB of free space for a few minutes. It keeps about 0.5 GB.")
    from ss_disc import Disc
    print("Checking the disc image...", flush=True)
    source = digest(image)
    with tempfile.TemporaryDirectory(dir=ADDED, prefix=".making-") as work:
        work = Path(work)
        disc = image
        if packed:
            print("Opening the disc image...", flush=True)
            disc = work / "disc.bin"
            # The reader checks every block of the image as it goes.
            with watched(disc, image):
                run([HERE / "tools/chdman.exe", "extractraw", "-i", image, "-o", disc], "The disc image could not be read. It may be damaged.")
        with Disc(disc) as opened:
            if PROGRAM not in opened.files:
                raise ValueError("This is another PlayStation 2 disc. Story mode needs Initial D Special Stage (SLPM-65268).")
        if roads:
            print("Making the roads...", flush=True)
            with concurrent.futures.ThreadPoolExecutor(max(1, min(4, (os.cpu_count() or 2) - 1))) as pool:
                for name, job in [(name, pool.submit(one_road, disc, work, name)) for name in roads]:
                    job.result()
                    print("Added the road " + name, flush=True)
        if done:
            return 0
        (work / "made").mkdir()
        print("Making the story's scenes...", flush=True)
        with concurrent.futures.ThreadPoolExecutor(max(1, min(8, (os.cpu_count() or 2) - 1))) as pool:
            jobs = [pool.submit(one_mission, disc, work, n) for n in range(len(ss_story.STAGES))]
            for done, job in enumerate(concurrent.futures.as_completed(jobs), 1):
                try:
                    job.result()
                except BaseException:
                    for other in jobs:
                        other.cancel()
                    raise
                print(f"Mission {done} of {len(jobs)}", flush=True)
        import ss_menus
        from ss_disc import DiscPath
        menus = work / "menus"
        menus.mkdir()
        with Disc(disc) as opened:
            ss_menus.menus(DiscPath(opened, "CDVD/DATA"), menus)
            ss_menus.display(DiscPath(opened, "CDVD/DATA"), menus)
        pack(menus, work / "made")
        ss_story.finish(work / "made")
        expected = json.loads((STORY / "checks.json").read_text())
        changed = [n for n, d in expected.items() if not (work / "made" / n).is_file() or digest(work / "made" / n) != d]
        if changed:  # Another edition of the disc, or a changed one. What could not be read has stopped above.
            print(f"{len(changed)} files differ from the tested disc's: " + ", ".join(changed[:10]))
        publish(work / "made", folder, ss_story.FORMAT, source)
    print("Story mode is ready.")
    return 0


def tidy():
    """What an interrupted run left."""
    from disc_portable import plain
    for path in ADDED.glob(".making-*") if ADDED.is_dir() else ():
        shutil.rmtree(plain(path), ignore_errors=True)
    for name in ("story", "reflections"):
        folder, old = ADDED / name, ADDED / (name + ".old")
        if old.is_dir() and not folder.exists():
            os.replace(plain(old), folder)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("reflections", "find-story", "story"))
    parser.add_argument("--chd", type=Path)
    parser.add_argument("--security", type=Path)
    parser.add_argument("--image", type=Path)
    args = parser.parse_args()
    if args.action == "find-story":
        sys.path.insert(0, str(STORY))
        from ss_tables import FORMAT
        if receipt(ADDED / "story", FORMAT) and not missing_roads():
            return 0
        found = find_story()
        print(found or "")
        return 0 if found else 3
    tidy()
    return reflections(args.chd, args.security) if args.action == "reflections" else story(args.image)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, AssertionError) as error:
        sys.exit(str(error) or "The disc's files are not in the expected form.")
