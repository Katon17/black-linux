import contextlib
import importlib.util
import io
import struct
import subprocess
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("converter", ROOT / "tools/black_hd_converter.py")
conv = importlib.util.module_from_spec(spec)
spec.loader.exec_module(conv)


def png_chunk(chunk_type, payload):
    crc = zlib.crc32(chunk_type + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + chunk_type + payload + struct.pack(">I", crc)


class ConverterTests(unittest.TestCase):
    def test_tgp_hash_vectors(self):
        self.assertEqual(conv.tgp_hash(b""), 0x65C9BAFF1F964C07)
        self.assertEqual(conv.tgp_hash(b"abc"), 0xEEE34B917F778E7A)
        self.assertEqual(conv.tgp_hash(bytes(range(16))), 0x47EE096AA2C09E92)
        self.assertEqual(conv.tgp_hash(bytes(range(17))), 0xA151594822D73EE0)
        self.assertEqual(
            conv.tgp_hash(bytes(8), conv.tgp_hash(struct.pack("<III", 12, 64, 64))),
            0x80A905552BAE58BE,
        )

    def test_dxt5_alpha_boost(self):
        data = bytearray(144)
        data[:4] = b"DDS "
        data[84:88] = b"DXT5"
        data[128] = 64
        data[129] = 64
        out = conv.boost_dxt5_alpha(bytes(data))
        self.assertIsNotNone(out)
        self.assertEqual(out[128:130], bytes([128, 128]))

    def test_dxt5_alpha_skips_high_or_zero_alpha(self):
        high = bytearray(144)
        high[:4] = b"DDS "
        high[84:88] = b"DXT5"
        high[128] = 200
        zero = bytearray(144)
        zero[:4] = b"DDS "
        zero[84:88] = b"DXT5"
        self.assertIsNone(conv.boost_dxt5_alpha(bytes(high)))
        self.assertIsNone(conv.boost_dxt5_alpha(bytes(zero)))

    def test_png_alpha_boost_and_limit(self):
        raw = b"\x00" + bytes([10, 20, 30, 80])
        ihdr = struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)
        png = (
            b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", ihdr)
            + png_chunk(b"IDAT", zlib.compress(raw))
            + png_chunk(b"IEND", b"")
        )
        out = conv.boost_png_alpha(png)
        self.assertIsNotNone(out)
        raw2 = zlib.decompress(out[out.index(b"IDAT") + 4:])
        self.assertEqual(raw2[4], 160)

        raw_high = b"\x00" + bytes([10, 20, 30, 200])
        png_high = (
            b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", ihdr)
            + png_chunk(b"IDAT", zlib.compress(raw_high))
            + png_chunk(b"IEND", b"")
        )
        self.assertIsNone(conv.boost_png_alpha(png_high))

    def test_png_alpha_boost_corrupt_stream_returns_none(self):
        ihdr = struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)
        png = (
            b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", ihdr)
            + png_chunk(b"IDAT", b"not compressed data")
            + png_chunk(b"IEND", b"")
        )
        self.assertIsNone(conv.boost_png_alpha(png))

    def test_dry_run_needs_no_pack_and_writes_nothing(self):
        fmt, w, h = 12, 4, 4
        pixels = bytes(range(8))
        key = 0xCBF29CE484222325
        for (word,) in struct.iter_unpack("<Q", pixels):
            key = ((key ^ word) * 0x100000001B3) & ((1 << 64) - 1)
        header = bytearray(128)
        header[:13] = b"\x01\x00\x04\x00\x80\x00\x00\x00\x00\x00\x00\x00\x29"
        header[13] = fmt
        struct.pack_into("<III", header, 52, fmt, w, h)
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)
            game = home / "game"
            game.mkdir()
            (game / "Black.iso").write_bytes(bytes(header) + pixels)
            map_file = home / "pack.map"
            map_file.write_text(f"{key:016x} 4 4 c image.dds\n", encoding="utf-8")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                conv.main(["--home", str(home), "--map", str(map_file), "--dry-run"])
            self.assertIn("Found 1 DXT replacements.", out.getvalue())
            self.assertEqual(sorted(p.name for p in home.iterdir()), ["game", "pack.map"])
            self.assertFalse((home / "black.toml").exists())
            self.assertFalse((home / "textures").exists())

    def test_settings_update_existing_and_missing_before_keys_table(self):
        text = "custom_textures = false\ndump_textures = true\n[keys]\nfire = 'LMB'\n"
        out = conv.update_settings(text)
        self.assertEqual(
            out.splitlines()[:2], ["custom_textures = true", "dump_textures = false"]
        )
        self.assertIn("texture_dump_format = 0", out.splitlines()[:3])
        self.assertLess(out.index("texture_dump_format = 0"), out.index("[keys]"))
        old = "bloom = true\n[keys]\nfire = 'LMB'\n"
        out2 = conv.update_settings(old)
        lines = out2.splitlines()
        for line in ("custom_textures = true", "dump_textures = false", "texture_dump_format = 0"):
            self.assertLess(lines.index(line), lines.index("[keys]"))

    def test_settings_update_rejects_duplicates_and_preserves_tables(self):
        duplicate = "custom_textures = true\ncustom_textures = false\n"
        with self.assertRaises(ValueError):
            conv.update_settings(duplicate)

        table = "[settings]\ncustom_textures = false\n"
        out = conv.update_settings(table)
        lines = out.splitlines()
        self.assertEqual(lines[0], "custom_textures = true")
        self.assertIn("custom_textures = false", lines)
        self.assertLess(lines.index("custom_textures = true"), lines.index("[settings]"))

        commented = "custom_textures = false # keep\n"
        out2 = conv.update_settings(commented)
        self.assertEqual(out2.splitlines()[0], "custom_textures = true # keep")

        no_table = "bloom = true\n"
        out3 = conv.update_settings(no_table)
        self.assertEqual(
            out3.splitlines()[-3:],
            ["custom_textures = true", "dump_textures = false", "texture_dump_format = 0"],
        )

    def test_find_pack_ignores_downloading_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            (folder / "Unconfirmed 57079.crdownload").write_bytes(b"partial")
            with self.assertRaises(ValueError) as raised:
                conv.find_pack(folder)
            self.assertIn("RAR", str(raised.exception))

    def test_find_pack_accepts_one_complete_rar(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            pack = folder / "PACK.RAR"
            pack.write_bytes(b"rar")
            (folder / "PACK.RAR.part").write_bytes(b"partial")
            (folder / "Unconfirmed 1.crdownload").write_bytes(b"partial")
            self.assertEqual(conv.find_pack(folder), pack)
            (folder / "other.rar").write_bytes(b"rar")
            with self.assertRaises(ValueError):
                conv.find_pack(folder)

    def test_mappings_with_synthetic_iso(self):
        fmt, w, h = 12, 4, 4
        pixels = bytes(range(8))
        key = 0xCBF29CE484222325
        for (word,) in struct.iter_unpack("<Q", pixels):
            key = ((key ^ word) * 0x100000001B3) & ((1 << 64) - 1)
        header = bytearray(128)
        header[:13] = b"\x01\x00\x04\x00\x80\x00\x00\x00\x00\x00\x00\x00\x29"
        header[13] = fmt
        struct.pack_into("<III", header, 52, fmt, w, h)
        with tempfile.TemporaryDirectory() as tmp:
            iso = Path(tmp) / "tiny.iso"
            iso.write_bytes(bytes(header) + pixels)
            map_text = f"{key:016x} 4 4 c image.dds\n"
            targets = conv.mappings(iso, map_text)
            expect = f"{conv.tgp_hash(pixels, conv.tgp_hash(struct.pack('<III', fmt, w, h))):016x}"
            self.assertEqual(targets, {expect: "image.dds"})

    def test_install_skip_upgrade_and_conflict(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            staging = root / "staging"
            staging.mkdir()
            raw = bytearray(144)
            raw[:4] = b"DDS "
            raw[84:88] = b"DXT5"
            raw[128] = 64
            raw[129] = 64
            (staging / "tex.dds").write_bytes(bytes(raw))
            output = root / "out"
            targets = {"abc123": "tex.dds"}

            self.assertEqual(conv.install(targets, staging, output), 1)
            dest = output / "abc123.dds"
            boosted = dest.read_bytes()
            self.assertEqual(boosted[128:130], bytes([128, 128]))
            self.assertEqual(list(output.glob("*.tmp")), [])

            self.assertEqual(conv.install(targets, staging, output), 0)
            self.assertEqual(dest.read_bytes(), boosted)

            dest.write_bytes(bytes(raw))
            self.assertEqual(conv.install(targets, staging, output), 1)
            self.assertEqual(dest.read_bytes(), boosted)

            dest.write_bytes(b"different")
            with self.assertRaises(ValueError):
                conv.install(targets, staging, output)
            self.assertEqual(dest.read_bytes(), b"different")

    def test_extract_pack_requires_extractor(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            archive = root / "pack.rar"
            archive.write_bytes(b"not really rar")
            with mock.patch.object(conv.shutil, "which", return_value=None):
                with self.assertRaises(ValueError) as raised:
                    conv.extract_pack(archive, root / "staging", {"image.dds"})
            message = str(raised.exception)
            for tool in ("unrar", "bsdtar", "7z"):
                self.assertIn(tool, message)

    def test_extract_pack_rejects_unsafe_member_paths(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            archive = root / "pack.rar"
            archive.write_bytes(b"rar")
            for member in (b"../image.dds\n", b"/image.dds\n", b"C:\\image.dds\n", b"foo\\..\\image.dds\n"):
                fake = subprocess.CompletedProcess([], 0, stdout=member, stderr=b"")
                with (
                    mock.patch.object(
                        conv.shutil,
                        "which",
                        side_effect=lambda name: "/usr/bin/bsdtar" if name == "bsdtar" else None,
                    ),
                    mock.patch.object(conv.subprocess, "run", return_value=fake) as run,
                ):
                    with self.assertRaises(ValueError):
                        conv.extract_pack(archive, root / "staging", {"image.dds"})
                    self.assertEqual(run.call_count, 1)

    def test_extract_pack_rejects_symlinks(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            archive = root / "pack.rar"
            archive.write_bytes(b"rar")
            calls = []

            def fake_run(command, **kwargs):
                calls.append(command)
                if "-tf" in command:
                    return subprocess.CompletedProcess(command, 0, stdout=b"dir/image.dds\n", stderr=b"")
                out = Path(command[command.index("-C") + 1])
                (out / "dir").mkdir()
                (out / "dir" / "image.dds").symlink_to("/etc/passwd")
                return subprocess.CompletedProcess(command, 0, stdout=b"", stderr=b"")

            with (
                mock.patch.object(
                    conv.shutil,
                    "which",
                    side_effect=lambda name: "/usr/bin/bsdtar" if name == "bsdtar" else None,
                ),
                mock.patch.object(conv.subprocess, "run", side_effect=fake_run),
            ):
                with self.assertRaises(ValueError) as raised:
                    conv.extract_pack(archive, root / "staging", {"image.dds"})
            self.assertIn("symlink", str(raised.exception).lower())
            self.assertEqual(len(calls), 2)


if __name__ == "__main__":
    unittest.main()
