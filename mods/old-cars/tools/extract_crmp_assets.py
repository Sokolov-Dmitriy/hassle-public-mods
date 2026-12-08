#!/usr/bin/env python3
"""Extract original car brand SVG logos and 3D vehicle badge textures from local RADMIR CRMP."""

import hashlib
import json
import os
import re
import struct
import zipfile
import zlib

CRMP_DIR = os.environ.get("CRMP_DIR", r"C:\Program Files (x86)\RADMIR Games\RADMIR CRMP")
VEHICLE_TXD = os.path.join(CRMP_DIR, "CustomSAA2", "VEHICLE.TXD")
UI_ASSETS_DIR = os.path.join(CRMP_DIR, "uiresources", "assets")
GAME_ANALYSIS_JS = r"d:\development\reseller\game-analysis\js"
OUT_ASSETS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "assets"))

MAX_ZIP_BYTES = 2_400_000  # Host HTTP limit is 4 MB; keep each pack <= 2.4 MB.
MAX_BADGE_DIM = 1024
SKIP_SVGS = {
    "none3.svg",
    "none4.svg",
    "empty.svg",
    "trailer.svg",
    "trailer2.svg",
    "vector.svg",
}


def sha256_hex(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def encode_png_rgba(width: int, height: int, rgba: bytes, has_alpha: bool = True) -> bytes:
    """Encode raw RGBA (4 bytes/px) into RGBA or RGB PNG using stdlib zlib."""
    if has_alpha:
        color_type = 6
        stride = width * 4
        raw = bytearray((stride + 1) * height)
        for y in range(height):
            row_off = y * (stride + 1)
            src_off = y * stride
            raw[row_off] = 0
            raw[row_off + 1 : row_off + 1 + stride] = rgba[src_off : src_off + stride]
    else:
        color_type = 2
        stride = width * 3
        raw = bytearray((stride + 1) * height)
        for y in range(height):
            row_off = y * (stride + 1)
            src_off = y * width * 4
            raw[row_off] = 0
            dst = row_off + 1
            for x in range(width):
                p = src_off + x * 4
                raw[dst] = rgba[p]
                raw[dst + 1] = rgba[p + 1]
                raw[dst + 2] = rgba[p + 2]
                dst += 3

    def chunk(tag: bytes, payload: bytes) -> bytes:
        body = tag + payload
        return struct.pack(">I", len(payload)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")


def _rgb565_to_rgb888(c: int) -> tuple[int, int, int]:
    r = (c >> 11) & 0x1F
    g = (c >> 5) & 0x3F
    b = c & 0x1F
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))


def decode_dxt(fourcc: bytes, width: int, height: int, src: bytes, dxt1_has_alpha: bool) -> bytes:
    """Decode DXT1, DXT3, or DXT5 into RGBA bytes."""
    bw = (width + 3) // 4
    bh = (height + 3) // 4
    out = bytearray(width * height * 4)
    block_size = 8 if fourcc == b"DXT1" else 16
    expected = bw * bh * block_size
    if len(src) < expected:
        raise ValueError(f"Short {fourcc!r} buffer: got {len(src)}, expected {expected}")

    pos = 0
    for by in range(bh):
        for bx in range(bw):
            alpha_vals = [255] * 16
            if fourcc == b"DXT3":
                ab = src[pos : pos + 8]
                pos += 8
                for i in range(16):
                    nibble = (ab[i // 2] >> (4 * (i & 1))) & 0x0F
                    alpha_vals[i] = (nibble << 4) | nibble
            elif fourcc == b"DXT5":
                a0, a1 = src[pos], src[pos + 1]
                bits = int.from_bytes(src[pos + 2 : pos + 8], "little")
                pos += 8
                lut = [a0, a1, 0, 0, 0, 0, 0, 0]
                if a0 > a1:
                    for k in range(1, 7):
                        lut[k + 1] = ((7 - k) * a0 + k * a1) // 7
                else:
                    for k in range(1, 5):
                        lut[k + 1] = ((5 - k) * a0 + k * a1) // 5
                    lut[6] = 0
                    lut[7] = 255
                for i in range(16):
                    alpha_vals[i] = lut[(bits >> (3 * i)) & 0x07]

            c0, c1, cbits = struct.unpack_from("<HHI", src, pos)
            pos += 8
            r0, g0, b0 = _rgb565_to_rgb888(c0)
            r1, g1, b1 = _rgb565_to_rgb888(c1)
            colors = [
                (r0, g0, b0, 255),
                (r1, g1, b1, 255),
                (0, 0, 0, 255),
                (0, 0, 0, 255),
            ]
            if fourcc != b"DXT1" or c0 > c1:
                colors[2] = ((2 * r0 + r1) // 3, (2 * g0 + g1) // 3, (2 * b0 + b1) // 3, 255)
                colors[3] = ((r0 + 2 * r1) // 3, (g0 + 2 * g1) // 3, (b0 + 2 * b1) // 3, 255)
            else:
                colors[2] = ((r0 + r1) // 2, (g0 + g1) // 2, (b0 + b1) // 2, 255)
                colors[3] = (0, 0, 0, 0 if dxt1_has_alpha else 255)

            for py in range(4):
                y = by * 4 + py
                if y >= height:
                    continue
                for px in range(4):
                    x = bx * 4 + px
                    if x >= width:
                        continue
                    idx = py * 4 + px
                    cidx = (cbits >> (2 * idx)) & 0x03
                    r, g, b, ca = colors[cidx]
                    a = ca if fourcc == b"DXT1" else alpha_vals[idx]
                    off = (y * width + x) * 4
                    out[off] = r
                    out[off + 1] = g
                    out[off + 2] = b
                    out[off + 3] = a
    return bytes(out)


def extract_txd_badges() -> list[tuple[str, bytes]]:
    with open(VEHICLE_TXD, "rb") as f:
        data = f.read()

    root_type, _, _ = struct.unpack_from("<III", data, 0)
    if root_type != 0x16:
        raise ValueError(f"Expected RW TXD root 0x16, got 0x{root_type:x}")

    pos = 12
    seen: dict[str, bytes] = {}
    while pos + 12 <= len(data):
        ct, csz, _ = struct.unpack_from("<III", data, pos)
        if ct == 0x15:
            st, ssz, _ = struct.unpack_from("<III", data, pos + 12)
            if st != 0x01 or pos + 24 + ssz > len(data):
                raise ValueError(f"Corrupt RW TextureNative struct at {pos}")
            s = data[pos + 24 : pos + 24 + ssz]
            name = s[8:40].split(b"\x00", 1)[0].decode("latin1", "replace").strip()
            if "badge" in name.lower():
                rfmt, _, w, h, _, _, _, comp = struct.unpack_from("<IIHHBBBB", s, 72)
                fourcc = s[76:80]
                if w > MAX_BADGE_DIM or h > MAX_BADGE_DIM or w == 0 or h == 0:
                    raise ValueError(f"Unexpected dimensions for {name}: {w}x{h}")
                mip0_size = struct.unpack_from("<I", s, 88)[0]
                mip0 = s[92 : 92 + mip0_size]
                dxt1_alpha = fourcc == b"DXT1" and ((rfmt & 0x0F00) == 0x0100 or comp == 9)
                rgba = decode_dxt(fourcc, w, h, mip0, dxt1_has_alpha=dxt1_alpha)
                has_alpha = (fourcc in (b"DXT3", b"DXT5")) or dxt1_alpha
                if has_alpha:
                    # Drop alpha channel when every pixel is opaque to reduce zip size.
                    has_alpha = any(rgba[i] != 255 for i in range(3, len(rgba), 4))
                png_bytes = encode_png_rgba(w, h, rgba, has_alpha=has_alpha)
                seen[name] = png_bytes
        pos += 12 + csz

    return sorted(seen.items(), key=lambda kv: kv[0].lower())


def extract_ui_svgs() -> list[tuple[str, bytes]]:
    wanted: set[str] = set()
    for fname in ("trailer.js", "trailer2.js"):
        path = os.path.join(GAME_ANALYSIS_JS, fname)
        with open(path, "r", encoding="utf-8") as f:
            txt = f.read()
        for match in re.findall(r'new URL\("([^"]+\.svg)"', txt):
            low = match.lower()
            if low in SKIP_SVGS:
                continue
            wanted.add(match)

    available = {f.lower(): os.path.join(UI_ASSETS_DIR, f) for f in os.listdir(UI_ASSETS_DIR) if f.lower().endswith(".svg")}
    svgs: dict[str, bytes] = {}
    missing = []
    for name in sorted(wanted, key=str.lower):
        key = name.lower()
        src_path = available.get(key)
        if not src_path:
            missing.append(name)
            continue
        with open(src_path, "rb") as f:
            svgs[key] = f.read()

    if missing:
        raise FileNotFoundError(f"Missing SVGs in CRMP uiresources/assets: {missing}")
    return sorted(svgs.items(), key=lambda kv: kv[0])


def write_zip(path: str, entries: list[tuple[str, bytes]]) -> dict:
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for arcname, payload in entries:
            zf.writestr(arcname, payload)
    with open(path, "rb") as f:
        raw = f.read()
    return {
        "file": os.path.basename(path),
        "bytes": len(raw),
        "sha256": sha256_hex(raw),
        "count": len(entries),
    }


def main() -> None:
    os.makedirs(OUT_ASSETS_DIR, exist_ok=True)
    for old in os.listdir(OUT_ASSETS_DIR):
        if old.endswith(".zip") or old == "manifest.json":
            os.remove(os.path.join(OUT_ASSETS_DIR, old))

    svgs = extract_ui_svgs()
    logos_zip = os.path.join(OUT_ASSETS_DIR, "ui_logos.zip")
    logos_meta = write_zip(logos_zip, svgs)
    if logos_meta["bytes"] > MAX_ZIP_BYTES:
        raise ValueError(f"ui_logos.zip too large: {logos_meta['bytes']} > {MAX_ZIP_BYTES}")

    badges = extract_txd_badges()
    # Greedily partition into badge packs strictly under MAX_ZIP_BYTES.
    badge_packs = []
    idx = 1
    cur: list[tuple[str, bytes]] = []
    cur_est = 0
    for name, png in badges:
        arc = f"{name}.png"
        # PNG is already compressed, so stored/deflated zip size ~= sum of PNGs + zip headers.
        if cur and cur_est + len(png) + 256 > MAX_ZIP_BYTES:
            pack_path = os.path.join(OUT_ASSETS_DIR, f"badges_p{idx}.zip")
            meta = write_zip(pack_path, cur)
            if meta["bytes"] > MAX_ZIP_BYTES:
                raise ValueError(f"{meta['file']} exceeded {MAX_ZIP_BYTES}: {meta['bytes']}")
            badge_packs.append(meta)
            idx += 1
            cur = []
            cur_est = 0
        cur.append((arc, png))
        cur_est += len(png) + 128

    if cur:
        pack_path = os.path.join(OUT_ASSETS_DIR, f"badges_p{idx}.zip")
        meta = write_zip(pack_path, cur)
        if meta["bytes"] > MAX_ZIP_BYTES:
            raise ValueError(f"{meta['file']} exceeded {MAX_ZIP_BYTES}: {meta['bytes']}")
        badge_packs.append(meta)

    manifest = {
        "schema": 1,
        "ui_logos": logos_meta,
        "badge_packs": badge_packs,
        "badge_count": len(badges),
        "svg_count": len(svgs),
    }
    manifest_path = os.path.join(OUT_ASSETS_DIR, "manifest.json")
    with open(manifest_path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")

    print(f"Extracted {len(svgs)} SVGs -> {logos_meta['file']} ({logos_meta['bytes']} bytes)")
    print(f"Extracted {len(badges)} PNG badges -> {len(badge_packs)} packs:")
    for p in badge_packs:
        print(f"  {p['file']}: {p['count']} files, {p['bytes']} bytes, sha256={p['sha256'][:12]}...")


if __name__ == "__main__":
    main()
