#!/usr/bin/env python3
"""
verify.py — מוודא שה-packfile מכיל בדיוק את הקבצים, בלי git.

  python3 verify.py <file.pack> <manifest.json> [--root DIR] [--extract DIR]
  python3 verify.py <file.pack> <manifest.json> --refs <bare>/packed-refs [--root DIR]

  בלי root_tree ב-manifest: מצב blobs בלבד. הנתיבים באים מ-refs/blobs/<path> ב-packed-refs
  (או מה-manifest), ובודקים שאין ב-pack אף אובייקט שאינו blob.

1. קורא את ה-pack בעצמו: כותרת, אובייקטים (zlib), ‏ofs/ref-delta, ‏SHA-1 בסוף הקובץ.
2. מחשב לכל אובייקט את ה-SHA-1 של git: sha1("<type> <size>\\0" + data).
3. עובר על ה-tree הראשי ברקורסיה ובונה path → blob.
4. משווה ל-manifest: אותם נתיבים, אותו blob, אותו גודל ואותו sha256.
5. עם --root: משווה בית-בבית לקבצים שעל הדיסק.
6. עם --extract: כותב את הקבצים מה-pack לתיקייה.
יוצא עם 0 רק אם הכל זהה.
"""
import hashlib
import json
import sys
import zlib
from pathlib import Path

TYPES = {1: "commit", 2: "tree", 3: "blob", 4: "tag"}
OFS_DELTA, REF_DELTA = 6, 7


def git_sha(kind: str, data: bytes) -> str:
    return hashlib.sha1(f"{kind} {len(data)}\0".encode() + data).hexdigest()


def inflate(buf: bytes, pos: int) -> tuple[bytes, int]:
    d = zlib.decompressobj()
    out = d.decompress(buf[pos:])
    return out, len(buf) - pos - len(d.unused_data)


def varint(data: bytes, pos: int) -> tuple[int, int]:
    value = shift = 0
    while True:
        b = data[pos]; pos += 1
        value |= (b & 0x7F) << shift; shift += 7
        if not b & 0x80:
            return value, pos


def apply_delta(base: bytes, delta: bytes) -> bytes:
    src_size, pos = varint(delta, 0)
    dst_size, pos = varint(delta, pos)
    if src_size != len(base):
        raise ValueError("delta: base size mismatch")
    out = bytearray()
    while pos < len(delta):
        op = delta[pos]; pos += 1
        if op & 0x80:                                   # copy מה-base
            off = size = 0
            for i in range(4):
                if op & (1 << i): off |= delta[pos] << (8 * i); pos += 1
            for i in range(3):
                if op & (1 << (4 + i)): size |= delta[pos] << (8 * i); pos += 1
            out += base[off: off + (size or 0x10000)]
        elif op:                                        # insert
            out += delta[pos: pos + op]; pos += op
        else:
            raise ValueError("delta: opcode 0")
    if len(out) != dst_size:
        raise ValueError("delta: result size mismatch")
    return bytes(out)


def read_pack(path: str) -> dict[str, tuple[str, bytes]]:
    buf = Path(path).read_bytes()
    if hashlib.sha1(buf[:-20]).digest() != buf[-20:]:
        raise ValueError("pack: trailer SHA-1 mismatch")
    if buf[:4] != b"PACK" or int.from_bytes(buf[4:8], "big") not in (2, 3):
        raise ValueError("pack: bad header")
    count = int.from_bytes(buf[8:12], "big")

    raw = {}                                            # offset → (type, data | delta, base)
    pos = 12
    for _ in range(count):
        start = pos
        b = buf[pos]; pos += 1
        kind, size, shift = (b >> 4) & 7, b & 0x0F, 4
        while b & 0x80:
            b = buf[pos]; pos += 1
            size |= (b & 0x7F) << shift; shift += 7
        base = None
        if kind == OFS_DELTA:
            b = buf[pos]; pos += 1
            off = b & 0x7F
            while b & 0x80:
                b = buf[pos]; pos += 1
                off = ((off + 1) << 7) | (b & 0x7F)
            base = ("ofs", start - off)
        elif kind == REF_DELTA:
            base = ("ref", buf[pos: pos + 20].hex()); pos += 20
        data, used = inflate(buf, pos)
        if len(data) != size:
            raise ValueError(f"pack: size mismatch at {start}")
        pos += used
        raw[start] = (kind, data, base)
    if pos != len(buf) - 20:
        raise ValueError("pack: trailing bytes")

    by_off: dict[int, tuple[str, bytes]] = {}
    by_sha: dict[str, tuple[str, bytes]] = {}

    def resolve(off: int) -> tuple[str, bytes]:
        if off in by_off:
            return by_off[off]
        kind, data, base = raw[off]
        if base is None:
            obj = (TYPES[kind], data)
        else:
            bkind, bdata = resolve(base[1]) if base[0] == "ofs" else by_sha[base[1]]
            obj = (bkind, apply_delta(bdata, data))
        by_off[off] = obj
        by_sha[git_sha(*obj)] = obj
        return obj

    for off in raw:
        resolve(off)
    return by_sha


def walk_tree(objs: dict, sha: str, prefix: str = "") -> dict[str, str]:
    kind, data = objs[sha]
    if kind != "tree":
        raise ValueError(f"{sha} is not a tree")
    out, pos = {}, 0
    while pos < len(data):
        sp = data.index(b" ", pos); nul = data.index(b"\0", sp)
        mode, name = data[pos:sp].decode(), data[sp + 1: nul].decode()
        child = data[nul + 1: nul + 21].hex(); pos = nul + 21
        path = prefix + name
        if mode == "40000":
            out.update(walk_tree(objs, child, path + "/"))
        else:
            out[path] = child
    return out


def main(argv: list[str]) -> int:
    if len(argv) < 3:
        print(__doc__); return 2
    pack, manifest = argv[1], json.loads(Path(argv[2]).read_text(encoding="utf-8"))
    root = argv[argv.index("--root") + 1] if "--root" in argv else None
    extract = argv[argv.index("--extract") + 1] if "--extract" in argv else None

    refs_file = argv[argv.index("--refs") + 1] if "--refs" in argv else None

    objs = read_pack(pack)
    want = {f["path"]: f for f in manifest["files"]}
    bad = []
    if "root_tree" in manifest:
        tree = walk_tree(objs, manifest["root_tree"])
    else:                                               # blobs בלבד, בלי tree
        kinds = {k for k, _ in objs.values()}
        if kinds != {"blob"}:
            bad.append(f"pack is not blob-only: {sorted(kinds)}")
        if refs_file:
            tree = {}
            for line in Path(refs_file).read_text().splitlines():
                if line.startswith(("#", "^")): continue
                sha, ref = line.split(" ", 1)
                if ref.startswith("refs/blobs/"): tree[ref[len("refs/blobs/"):]] = sha
        else:
            tree = {p: f["blob"] for p, f in want.items()}

    if set(tree) != set(want):
        bad.append(f"paths differ: only in pack {sorted(set(tree) - set(want))}, "
                   f"only in manifest {sorted(set(want) - set(tree))}")
    for path, f in sorted(want.items()):
        blob = tree.get(path)
        if blob != f["blob"] or blob not in objs:
            bad.append(f"{path}: blob {blob} != {f['blob']}"); continue
        data = objs[blob][1]
        if len(data) != f["bytes"] or hashlib.sha256(data).hexdigest() != f["sha256"]:
            bad.append(f"{path}: size/sha256 mismatch")
        if root is not None:
            disk = Path(root, path)
            if not disk.is_file() or disk.read_bytes() != data:
                bad.append(f"{path}: differs from {disk}")
        if extract is not None:
            out = Path(extract, path); out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(data)

    print(f"pack objects: {len(objs)}   files: {len(want)}   "
          f"root tree: {manifest.get('root_tree', 'none (blobs only)')}")
    for b in bad:
        print("MISMATCH", b)
    print("OK — the pack holds exactly these files" if not bad else f"FAILED: {len(bad)} mismatch(es)")
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
