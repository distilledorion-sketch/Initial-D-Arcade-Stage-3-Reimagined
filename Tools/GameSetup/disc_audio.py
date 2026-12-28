"""Materialize sound driver records and music scores from a verified disc extraction."""
import concurrent.futures
import ctypes
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

def reuse_score(previous, relative, expected, destination):
    if previous is None or expected is None:
        return False
    from disc_portable import plain
    try:
        source = plain(previous / relative)
        if not source.is_file() or source.stat().st_size > 16 * 1024 * 1024:
            return False
        score = source.read_bytes()
    except (OSError, ValueError):
        return False
    if hashlib.sha256(score).hexdigest() != expected:
        return False
    destination.write_bytes(score)
    return True

def song_workers():
    """Every song is worked out by itself on one processor core, with up to about 160 MB of memory."""
    cores = os.cpu_count() or 2
    class Status(ctypes.Structure):
        _fields_ = [("size", ctypes.c_uint32), ("load", ctypes.c_uint32)] + [(n, ctypes.c_uint64) for n in (
            "total", "free", "page_total", "page_free", "virtual_total", "virtual_free", "extended")]
    status = Status(size=ctypes.sizeof(Status))
    room = 2
    if os.name == "nt" and ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
        room = status.free // 2 // (160 << 20)
    return max(2, min(cores - 2, room, 16))


def generate(game, project, converters, dependency_path=None, only_missing=False, previous=None, reference=None, stopped=None, effects=True, songs=True):
    host = game / "driveA/HOSTFS"
    program = (game / "idas3_main_0C020000.bin").read_bytes()
    from arcade_program import BASE, identify
    cue_table = identify(program).music_cues
    banks = host / "sound/pack"
    audio = project / "data/original_audio"
    # Each 80-byte descriptor starts with the filename, followed by its command and volume.
    cues = {}
    for index in range(39):
        start = cue_table - BASE + 80 * index
        filename = program[start:start + 64].split(b"\0", 1)[0].decode("ascii")
        name = Path(filename).stem
        if filename != name + ".bin" or not name.replace("_", "").isalnum():
            raise ValueError("Unexpected disc music filename.")
        cues.setdefault(name, index)
    with tempfile.TemporaryDirectory(prefix=".sound-", dir=project.parent) as temporary:
        scratch = Path(temporary)
        env = dict(os.environ, IDAS3_AUDIO_PROJECT=str(project), IDAS3_AUDIO_WORK=str(scratch),
                   IDAS3_AUDIO_DRIVER=str(host / "binary/AICADRV.bin"))
        if dependency_path:
            env["PYTHONPATH"] = str(dependency_path)
        def command(filename, *args, scope, log):
            cmd = [sys.executable, str(converters / (filename + ".py")), *map(str,args)]
            log.flush()
            start = log.tell()
            result = subprocess.run(cmd, env=scope, stdout=log, stderr=subprocess.STDOUT)
            if result.returncode:
                with open(log.name, "rb") as reader:
                    end = reader.seek(0, os.SEEK_END)
                    reader.seek(max(start, end - 8192))
                    tail = reader.read().decode("utf-8", errors="replace").strip()
                raise ValueError(f"{Path(log.name).stem}: {filename} stopped (exit code {result.returncode}).\n{tail}")
        if effects:
            with (project.parent / (project.name + "-sounds.log")).open("wb") as log:
                command("import_original_oneshot", scope=env, log=log)
        if not songs:
            return
        def score(item):
            name, index = item
            if stopped is not None and stopped.is_set():
                return None
            directory = audio / ("selection" if index < 3 else "music")
            directory.mkdir(parents=True, exist_ok=True)
            dest = directory / (name.lower() + ".idms")
            if only_missing and dest.is_file():
                return
            original = banks / (name + ".bin.nz")
            shutil.copyfile(original, directory / (name + ".dtpk"))
            relative = dest.relative_to(project / "data").as_posix()
            if reuse_score(previous, relative, (reference or {}).get(relative), dest):
                return True
            # Keep captures private to this invocation and release them after each cue.
            with tempfile.TemporaryDirectory(prefix=name + "-", dir=scratch) as work:
                work = Path(work)
                shutil.copyfile(original, work / (name + "_sound.bin"))
                with (project.parent / (project.name + "-" + name + ".log")).open("wb") as log:
                    command("reference_original_music_sequence", name, "--cue-id", index,
                            scope=dict(env, IDAS3_AUDIO_WORK=str(work)), log=log)
                    command("fix_deferred_pitch", dest, scope=env, log=log)
                dest.with_suffix(".idms.lagged").unlink(missing_ok=True)
                print(f"Generated music: {name}\n", end="", flush=True)
        with concurrent.futures.ThreadPoolExecutor(max_workers=song_workers()) as workers:
            reused = sum(result is True for result in workers.map(score, cues.items()))
            if previous is not None:
                print(f"Reused {reused} of {len(cues)} verified music scores.", flush=True)

