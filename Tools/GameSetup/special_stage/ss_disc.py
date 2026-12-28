"""Reads the files of a player's own Special Stage disc image: .iso, .bin or .chd. Standard library only."""
import struct
from pathlib import Path

SECTOR = 2048
# Bytes per sector in the image, and where its 2048 bytes of data start.
LAYOUTS = ((2048, 0), (2352, 16), (2352, 24), (2448, 0), (2448, 16), (2448, 24))


class DiscError(ValueError):
    pass


class Disc:
    """The disc's files. Members of its AFS archives look like files in a folder with the archive's name."""

    def __init__(self, path):
        self.file = Path(path).open("rb")
        for self.unit, self.start in LAYOUTS:
            self.file.seek(16 * self.unit + self.start)
            head = self.file.read(6)
            if head == b"\x01CD001":
                break
        else:
            self.file.close()
            raise DiscError("This is not a PlayStation 2 disc image.")
        self.files = {}
        root = self.sectors(16, SECTOR)[156:190]
        self._folder("", *self._extent(root))
        for name in [n for n in self.files if n.endswith(".AFS")]:
            self._archive(name)

    def close(self):
        self.file.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def sectors(self, first, size, skip=0):
        """size bytes that begin skip bytes into sector first."""
        first, skip = first + skip // SECTOR, skip % SECTOR
        count = (skip + size + SECTOR - 1) // SECTOR
        self.file.seek(first * self.unit)
        raw = self.file.read(count * self.unit)
        if self.unit != SECTOR:
            raw = b"".join(raw[i + self.start:i + self.start + SECTOR] for i in range(0, len(raw), self.unit))
        data = raw[skip:skip + size]
        if len(data) != size:
            raise DiscError("The disc image ends too early. It may be damaged.")
        return data

    @staticmethod
    def _extent(record):
        return struct.unpack_from("<I", record, 2)[0], struct.unpack_from("<I", record, 10)[0]

    def _folder(self, prefix, at, size):
        data = self.sectors(at, size)
        i = 0
        while i < len(data):
            length = data[i]
            if not length:  # Records do not cross a sector.
                i = (i // SECTOR + 1) * SECTOR
                continue
            record = data[i:i + length]
            i += length
            name = record[33:33 + record[32]]
            if name in (b"\0", b"\1"):
                continue
            path = prefix + name.decode("ascii").split(";")[0].rstrip(".")
            if record[25] & 2:
                self._folder(path + "/", *self._extent(record))
            else:
                self.files[path] = (*self._extent(record), 0)

    def _archive(self, name):
        at, size, _ = self.files[name]
        magic, count = struct.unpack("<4sI", self.sectors(at, 8))
        if magic != b"AFS\0" or count > 100000:
            raise DiscError("An archive on the disc cannot be read: " + name)
        table = list(struct.iter_unpack("<II", self.sectors(at, count * 8 + 8, 8)))
        entries, names = table[:count], table[count]
        if not names[0]:  # Some keep it just before the first member.
            first = min(o for o, n in entries if n)
            names = struct.unpack("<II", self.sectors(at, 8, first - 8))
        if any(o + n > size for o, n in entries) or names[1] < 48 * count or sum(names) > size:
            raise DiscError("An archive on the disc cannot be read: " + name)
        rows = self.sectors(at, 48 * count, names[0])
        for i, (offset, length) in enumerate(entries):
            member = rows[i * 48:i * 48 + 32].split(b"\0")[0].decode("cp932", "replace")
            self.files[name[:-4] + "/" + member] = (at, length, offset)

    def read(self, name):
        at, size, skip = self.files[name]
        return self.sectors(at, size, skip)


class DiscPath:
    """A file or folder of an open Disc, with the parts of pathlib.Path that the converters use."""

    def __init__(self, disc, path):
        self.disc, self.path = disc, path
        self.name = path.rsplit("/", 1)[-1]
        self.stem = self.name.rsplit(".", 1)[0]

    def __truediv__(self, name):
        return DiscPath(self.disc, self.path + "/" + name)

    def __lt__(self, other):
        return self.path < other.path

    @property
    def parent(self):
        return DiscPath(self.disc, self.path.rsplit("/", 1)[0])

    def exists(self):
        return self.path in self.disc.files

    def read_bytes(self):
        if not self.exists():
            raise DiscError("This file is not on the disc: " + self.path)
        return self.disc.read(self.path)

    def iterdir(self):
        start = self.path + "/"
        return [DiscPath(self.disc, n) for n in self.disc.files if n.startswith(start) and "/" not in n[len(start):]]

    def glob(self, pattern):
        from fnmatch import fnmatchcase
        return [p for p in self.iterdir() if fnmatchcase(p.name, pattern)]
