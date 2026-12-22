"""Convert BLACK HD Reimagined for TGP482 from a user's own Xbox ISO."""
from __future__ import annotations

import argparse
import hashlib
import mmap
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import urllib.request
import zlib
from pathlib import Path

MAP = "https://raw.githubusercontent.com/portingpete/Black-2006-Recomp/main/textures/black-hd-reimagined.map"
HEADER = re.compile(rb"\x01\x00\x04\x00\x80\x00\x00\x00\x00\x00\x00\x00\x29")
MASK = (1 << 64) - 1
A, B = 0x9E3779B97F4A7C15, 0xE7037ED1A0B428DB
BLOCK = {12: 8, 14: 16, 15: 16}
EXCLUDED = "42c4e9f8d51e56c7-559b3d2a3362506a-00006213.dds"
# PS2 GS uses 0..128 alpha (128 = 100% opaque), while Xbox/D3D12 uses 0..255.
# DXT5 recompression can slightly overshoot 128 (up to ~160), so any DXT5 DDS or
# RGBA PNG with 0 < max_alpha <= 160 is rescaled via min(255, alpha * 2) to prevent
# Xbox alpha-test from discarding foliage, metal grates, mesh, netting, and decals.
PS2_ALPHA_MAX = 160
SETTINGS = (
    ("custom_textures", "true"),
    ("dump_textures", "false"),
    ("texture_dump_format", "0"),
)
EXTRACTORS = ("unrar", "bsdtar", "7z")


def mix(x, y):
    product = x * y
    return (product & MASK) ^ (product >> 64)


def tgp_hash(data: bytes, seed: int = 1469598103934665603) -> int:
    seed ^= A
    end = len(data) // 16 * 16
    for x, y in struct.iter_unpack("<QQ", data[:end]):
        seed = mix(x ^ B, y ^ seed)
    tail = data[end:]
    if tail:
        x = int.from_bytes(tail[:8], "little")
        y = int.from_bytes(tail[-8:], "little") if len(tail) >= 8 else 0
        seed = mix(x ^ B, y ^ seed ^ len(tail))
    return mix(seed ^ A, len(data) ^ B)


def mappings(iso_path: Path, map_text: str) -> dict[str, str]:
    rows = {}
    for line in map_text.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        key, w, h, fmt, image = line.split()
        fmt = int(fmt, 16)
        if fmt in BLOCK and image.lower() != EXCLUDED:
            rows[int(key, 16), int(w), int(h), fmt] = image
    shapes = {row[1:] for row in rows}
    targets = {}
    with iso_path.open("rb") as disc, mmap.mmap(disc.fileno(), 0, access=mmap.ACCESS_READ) as data:
        for match in HEADER.finditer(data):
            start = match.start()
            if start + 128 > len(data):
                continue
            fmt, w, h = struct.unpack_from("<III", data, start + 52)
            if data[start + 13] != fmt or (w, h, fmt) not in shapes:
                continue
            size = ((w + 3) // 4) * ((h + 3) // 4) * BLOCK[fmt]
            if start + 128 + size > len(data):
                continue
            pixels = data[start + 128:start + 128 + size]
            key = 0xCBF29CE484222325
            for (word,) in struct.iter_unpack("<Q", pixels):
                key = ((key ^ word) * 0x100000001B3) & MASK
            image = rows.get((key, w, h, fmt))
            if image:
                target = f"{tgp_hash(pixels, tgp_hash(struct.pack('<III', fmt, w, h))):016x}"
                if targets.setdefault(target, image) != image:
                    raise ValueError(f"Conflicting replacements for {target}")
    return targets


def digest(path: Path) -> bytes:
    with path.open("rb") as file:
        return hashlib.file_digest(file, "sha256").digest()


def find_pack(folder: Path) -> Path:
    folder = Path(folder)
    try:
        entries = sorted(folder.iterdir(), key=lambda path: path.name)
    except OSError as error:
        raise ValueError(
            f"Cannot read pack folder {folder}; expected one completed RAR file (*.rar)."
        ) from error
    packs = [path for path in entries if path.is_file() and path.suffix.lower() == ".rar"]
    partials = [
        path
        for path in entries
        if path.name.lower().endswith((".crdownload", ".part"))
    ]
    if len(packs) != 1:
        message = f"Expected exactly one RAR pack (*.rar) in {folder}, found {len(packs)}."
        if partials:
            message += " A download may still be in progress (.crdownload/.part); wait for the RAR to finish."
        raise ValueError(message)
    return packs[0]


def update_settings(text: str) -> str:
    bom = "\ufeff" if text.startswith("\ufeff") else ""
    if bom:
        text = text[1:]
    newline = "\r\n" if "\r\n" in text else "\n"
    lines = text.splitlines(keepends=True)
    first_table = next(
        (index for index, line in enumerate(lines) if re.match(r"^[ \t]*\[", line)),
        len(lines),
    )
    found = {}
    for index in range(first_table):
        line = lines[index]
        if line.endswith("\r\n"):
            body, ending = line[:-2], "\r\n"
        elif line.endswith(("\n", "\r")):
            body, ending = line[:-1], line[-1]
        else:
            body, ending = line, ""
        for name, value in SETTINGS:
            match = re.match(
                r"^([ \t]*" + re.escape(name) + r"[ \t]*=[ \t]*)([^#\r\n]*?)([ \t]*(?:#[^\r\n]*)?)$",
                body,
            )
            if not match:
                continue
            if name in found:
                raise ValueError(f"Duplicate {name} setting in black.toml.")
            found[name] = index
            lines[index] = match.group(1) + value + match.group(3) + ending
            break
    missing = [f"{name} = {value}{newline}" for name, value in SETTINGS if name not in found]
    if missing:
        if first_table == len(lines) and lines and not lines[-1].endswith(("\n", "\r")):
            lines[-1] += newline
        lines[first_table:first_table] = missing
    return bom + "".join(lines)


def find_extractor() -> tuple[str, str]:
    for name in EXTRACTORS:
        executable = shutil.which(name)
        if executable:
            return name, executable
    raise ValueError(
        "No archive extractor found: install unrar, bsdtar, or 7z to extract the RAR pack."
    )


def _member_parts(member: str, is_dir: bool = False) -> list[str]:
    if not member or "\x00" in member:
        raise ValueError(f"Unsafe archive path: {member!r}")
    raw = member.rstrip("/\\") if is_dir else member
    if not raw or raw.startswith(("/", "\\")):
        raise ValueError(f"Unsafe archive path: {member}")
    normalized = raw.replace("\\", "/")
    if re.match(r"^[A-Za-z]:", normalized):
        raise ValueError(f"Unsafe archive path: {member}")
    parts = normalized.split("/")
    if any(part in ("", ".", "..") or ":" in part for part in parts):
        raise ValueError(f"Unsafe archive path: {member}")
    return parts


def _list_entries(kind: str, executable: str, archive: Path) -> list[tuple[str, bool, bool]]:
    if kind == "7z":
        command = [executable, "l", "-slt", "-ba", str(archive)]
    elif kind == "unrar":
        command = [executable, "lb", "-p-", "--", str(archive)]
    else:
        command = [executable, "-tf", str(archive)]
    result = subprocess.run(command, check=True, capture_output=True)
    output = result.stdout.decode(sys.getfilesystemencoding(), errors="replace")
    if kind == "7z":
        entries = []
        for block in re.split(r"\r?\n\r?\n", output.strip()):
            data = {}
            for line in block.splitlines():
                if " = " in line:
                    key, value = line.split(" = ", 1)
                    data[key.strip()] = value
            if "Path" not in data:
                continue
            attributes = data.get("Attributes", "")
            is_dir = data.get("Folder") == "+" or attributes.startswith("D")
            is_symlink = bool(data.get("Symbolic Link")) or any(
                token.startswith("l") for token in attributes.split()
            )
            entries.append((data["Path"], is_dir, is_symlink))
        return entries
    entries = []
    for line in output.splitlines():
        if not line:
            continue
        is_dir = line.endswith("/") if kind == "bsdtar" else False
        entries.append((line, is_dir, False))
    return entries


def extract_pack(archive: Path, staging: Path, names: set[str]) -> None:
    archive = Path(archive)
    staging = Path(staging)
    if not archive.is_file() or archive.suffix.lower() != ".rar":
        raise ValueError(f"Expected a completed RAR pack (*.rar), got: {archive}")
    kind, executable = find_extractor()
    required = {name.lower() for name in names}
    members = {}
    for member, is_dir, is_symlink in _list_entries(kind, executable, archive):
        parts = _member_parts(member, is_dir)
        if is_symlink:
            raise ValueError(f"Refusing symlink in RAR archive: {member}")
        if is_dir:
            continue
        base = parts[-1].lower()
        if base not in required:
            continue
        if base in members:
            raise ValueError(f"Ambiguous archive entry for {parts[-1]}.")
        members[base] = (member, parts)
    missing = required - members.keys()
    if missing:
        raise ValueError(
            f"The RAR is missing {len(missing)} required image(s), including {min(missing)}."
        )
    if not members:
        return
    unpacked = staging / "unpacked"
    unpacked.mkdir(parents=True)
    selected = [member for member, _ in members.values()]
    if kind == "unrar":
        command = [
            executable,
            "x",
            "-y",
            "-p-",
            "-o+",
            "--",
            str(archive),
            *selected,
            str(unpacked) + os.sep,
        ]
    elif kind == "bsdtar":
        command = [executable, "-xf", str(archive), "-C", str(unpacked), "--", *selected]
    else:
        command = [
            executable,
            "x",
            "-y",
            "-bd",
            f"-o{unpacked}",
            str(archive),
            "--",
            *selected,
        ]
    subprocess.run(command, check=True, capture_output=True)
    for root, dirs, files in os.walk(unpacked, followlinks=False):
        for name in dirs + files:
            path = Path(root) / name
            if path.is_symlink():
                raise ValueError(
                    f"Refusing symlink in RAR archive: {path.relative_to(unpacked)}"
                )
    unpacked_root = unpacked.resolve()
    for name, (member, parts) in members.items():
        source = unpacked.joinpath(*parts)
        if (
            source.is_symlink()
            or not source.is_file()
            or source.resolve().is_relative_to(unpacked_root) is False
            or source.stat().st_size <= 0
        ):
            raise ValueError(f"Invalid HD image: {member}")
        source.rename(staging / name)


def boost_dxt5_alpha(data: bytes) -> bytes | None:
    if len(data) < 128 or data[:4] != b"DDS " or data[84:88] != b"DXT5":
        return None
    end = 128 + ((len(data) - 128) // 16) * 16
    max_alpha = 0
    for i in range(128, end, 16):
        a0 = data[i]
        a1 = data[i + 1]
        if a0 > max_alpha:
            max_alpha = a0
        if a1 > max_alpha:
            max_alpha = a1
        if max_alpha > PS2_ALPHA_MAX:
            return None
    if max_alpha == 0:
        return None
    out = bytearray(data)
    for i in range(128, end, 16):
        a0 = out[i]
        a1 = out[i + 1]
        na0 = 255 if a0 >= 128 else a0 * 2
        na1 = 255 if a1 >= 128 else a1 * 2
        out[i] = na0
        out[i + 1] = na1
        # Preserve opacity if an 8-alpha block (a0 > a1) saturates both endpoints to 255,
        # which would otherwise switch to 6-alpha mode and make index 6 transparent.
        if a0 > a1 and na0 == na1:
            out[i + 2:i + 8] = b"\x00\x00\x00\x00\x00\x00"
    return bytes(out)


def _png_chunk(chunk_type: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + chunk_type + payload + struct.pack(">I", crc)


def boost_png_alpha(data: bytes) -> bytes | None:
    if len(data) < 33 or data[:8] != b"\x89PNG\r\n\x1a\n":
        return None
    pos = 8
    width = height = 0
    ihdr = None
    idat = bytearray()
    while pos + 12 <= len(data):
        length = struct.unpack_from(">I", data, pos)[0]
        ctype = data[pos + 4:pos + 8]
        chunk_end = pos + 8 + length
        if chunk_end + 4 > len(data):
            return None
        payload = data[pos + 8:chunk_end]
        pos = chunk_end + 4
        if ctype == b"IHDR":
            if length != 13:
                return None
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if bit_depth != 8 or color_type != 6 or comp != 0 or filt != 0 or interlace != 0:
                return None
            ihdr = payload
        elif ctype == b"IDAT":
            idat.extend(payload)
        elif ctype == b"IEND":
            break
    if not ihdr or not idat or width <= 0 or height <= 0:
        return None
    stride = width * 4
    try:
        raw = zlib.decompress(bytes(idat))
    except zlib.error:
        return None
    if len(raw) < height * (stride + 1):
        return None
    rows = []
    prev = bytearray(stride)
    max_alpha = 0
    off = 0
    for _ in range(height):
        ftype = raw[off]
        off += 1
        cur = bytearray(raw[off:off + stride])
        off += stride
        if ftype == 1:
            for x in range(4, stride):
                cur[x] = (cur[x] + cur[x - 4]) & 0xFF
        elif ftype == 2:
            for x in range(stride):
                cur[x] = (cur[x] + prev[x]) & 0xFF
        elif ftype == 3:
            for x in range(stride):
                left = cur[x - 4] if x >= 4 else 0
                cur[x] = (cur[x] + ((left + prev[x]) >> 1)) & 0xFF
        elif ftype == 4:
            for x in range(stride):
                a = cur[x - 4] if x >= 4 else 0
                b = prev[x]
                c = prev[x - 4] if x >= 4 else 0
                p = a + b - c
                pa = abs(p - a)
                pb = abs(p - b)
                pc = abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                cur[x] = (cur[x] + pr) & 0xFF
        elif ftype != 0:
            return None
        row_max = max(cur[3::4])
        if row_max > max_alpha:
            max_alpha = row_max
            if max_alpha > PS2_ALPHA_MAX:
                return None
        rows.append(cur)
        prev = cur
    if max_alpha == 0:
        return None
    out_raw = bytearray(height * (stride + 1))
    out_off = 0
    for row in rows:
        for x in range(3, stride, 4):
            a = row[x]
            row[x] = 255 if a >= 128 else a * 2
        out_raw[out_off] = 0
        out_raw[out_off + 1:out_off + 1 + stride] = row
        out_off += stride + 1
    compressed = zlib.compress(bytes(out_raw), level=6)
    return b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", compressed) + _png_chunk(b"IEND", b"")


def maybe_boost_ps2_alpha(ext: str, data: bytes) -> bytes | None:
    if ext == ".dds":
        return boost_dxt5_alpha(data)
    if ext == ".png":
        return boost_png_alpha(data)
    return None


def _publish(source: Path, dest: Path, expected: bytes, replace: bool) -> None:
    descriptor, name = tempfile.mkstemp(dir=dest.parent, prefix=dest.name + ".", suffix=".tmp")
    tmp = Path(name)
    try:
        with os.fdopen(descriptor, "wb") as dst:
            with source.open("rb") as src:
                shutil.copyfileobj(src, dst)
        if digest(tmp) != expected:
            raise OSError(f"Verification failed: {dest}")
        if replace:
            tmp.replace(dest)
        else:
            try:
                os.link(tmp, dest)
            except FileExistsError as error:
                raise ValueError(f"Existing file differs: {dest}") from error
    finally:
        tmp.unlink(missing_ok=True)


def install(targets: dict[str, str], staging: Path, output: Path) -> int:
    staging = Path(staging)
    output = Path(output)
    jobs = {}
    upgrade_from = {}
    for key, name in targets.items():
        ext = Path(name).suffix.lower()
        dest = output / (key + ext)
        raw_source = staging / name.lower()
        patched_bytes = maybe_boost_ps2_alpha(ext, raw_source.read_bytes()) if ext in (".dds", ".png") else None
        if patched_bytes is not None:
            patched = staging / f"alpha-boost-{key}{ext}"
            patched.write_bytes(patched_bytes)
            jobs[dest] = patched
            upgrade_from[dest] = digest(raw_source)
        else:
            jobs[dest] = raw_source

    hashes = {source: digest(source) for source in set(jobs.values())}
    pending = []
    for dest, source in jobs.items():
        if not dest.exists():
            pending.append((dest, False))
        else:
            current = digest(dest)
            if current == hashes[source]:
                continue
            if dest in upgrade_from and current == upgrade_from[dest]:
                pending.append((dest, True))
            else:
                raise ValueError(f"Existing file differs: {dest}")
    output.mkdir(parents=True, exist_ok=True)
    for dest, replace in pending:
        source = jobs[dest]
        _publish(source, dest, hashes[source], replace)
    return len(pending)


def _default_home() -> Path:
    black_home = os.environ.get("BLACK_HOME")
    if black_home:
        return Path(black_home).expanduser()
    xdg_data = os.environ.get("XDG_DATA_HOME")
    if xdg_data:
        return Path(xdg_data).expanduser() / "black-linux"
    return Path.home() / ".local/share/black-linux"


def _resolve_pack(folder: Path, explicit: Path | None) -> Path:
    if explicit is None:
        return find_pack(folder)
    pack = Path(explicit).expanduser()
    if not pack.is_file() or pack.suffix.lower() != ".rar":
        hint = ""
        if pack.name.lower().endswith((".crdownload", ".part")):
            hint = " The download may still be in progress; wait for the RAR to finish."
        raise ValueError(f"Expected a completed RAR pack (*.rar), got: {pack}.{hint}")
    return pack


def _check_config_unchanged(path: Path, original: bytes | None) -> None:
    changed = ValueError("black.toml changed during installation. Close the game and run again.")
    if original is None:
        if path.exists():
            raise changed
        return
    try:
        current = path.read_bytes()
    except OSError as error:
        raise changed from error
    if current != original:
        raise changed


def _write_config(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    descriptor, name = tempfile.mkstemp(dir=path.parent, prefix=path.name + ".", suffix=".tmp")
    tmp = Path(name)
    try:
        with os.fdopen(descriptor, "wb") as file:
            file.write(data)
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--home",
        type=Path,
        help="User data folder (default: $BLACK_HOME, else $XDG_DATA_HOME/black-linux, else ~/.local/share/black-linux).",
    )
    parser.add_argument(
        "--iso",
        type=Path,
        help="Xbox disc image (default: <home>/game/Black.iso).",
    )
    parser.add_argument(
        "--pack",
        type=Path,
        help="Completed HD texture RAR pack (default: the only *.rar file in <home>/game).",
    )
    parser.add_argument(
        "--map",
        type=Path,
        help=f"Use a local map instead of downloading {MAP}.",
    )
    parser.add_argument(
        "--output",
        type=Path,
        help="Replacement texture output folder (default: <home>/textures/replacement/hd-reimagined-tgp482).",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Scan the ISO and report matches without extracting or writing anything.",
    )
    return parser


def main(argv: list[str] | None = None) -> None:
    parser = build_parser()
    args = parser.parse_args(argv)
    home = args.home.expanduser() if args.home else _default_home()
    iso = args.iso.expanduser() if args.iso else home / "game" / "Black.iso"
    output = (
        args.output.expanduser()
        if args.output
        else home / "textures" / "replacement" / "hd-reimagined-tgp482"
    )
    config = home / "black.toml"
    try:
        if not iso.is_file():
            raise ValueError(f"ISO not found: {iso}")
        if args.map is not None:
            map_text = args.map.expanduser().read_text(encoding="utf-8-sig")
        else:
            with urllib.request.urlopen(MAP, timeout=30) as response:
                map_text = response.read().decode("utf-8-sig")
        targets = mappings(iso, map_text)
        if not targets:
            raise ValueError("No textures matched. This converter was tested with the Xbox USA ISO.")
        print(f"Found {len(targets)} DXT replacements.", flush=True)
        if args.dry_run:
            return
        pack = _resolve_pack(home / "game", args.pack)
        original = config.read_bytes() if config.exists() else None
        updated_text = update_settings(original.decode("utf-8-sig") if original is not None else "")
        updated = updated_text.encode("utf-8")
        with tempfile.TemporaryDirectory(prefix="black-hd-") as work:
            staging = Path(work)
            extract_pack(pack, staging, {image.lower() for image in targets.values()})
            installed = install(targets, staging, output)
        _check_config_unchanged(config, original)
        if updated != original:
            _write_config(config, updated)
        print(f"Verified {len(targets)} replacements ({installed} new) in {output}.")
        print("Enabled custom textures and disabled texture dumping in black.toml.")
    except (OSError, ValueError, struct.error, zlib.error, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Error: {error}\n")


if __name__ == "__main__":
    main()
