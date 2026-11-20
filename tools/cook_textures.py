"""Cook Windows-native BC textures and validate every KTX2, using project-local tools."""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("inputs", nargs="+", type=Path)
parser.add_argument("--texconv", type=Path, default=root / "downloads/texconv.exe")
parser.add_argument("--ktx", type=Path, default=root / "downloads/ktx-portable/bin/ktx.exe")
args = parser.parse_args()
scratch = root / "build" / "cook"
scratch.mkdir(parents=True, exist_ok=True)
for source in args.inputs:
    name = source.stem.lower()
    normal = "normal" in name or "nor_gl" in name
    color = not normal and "orm" not in name and "_arm" not in name
    dxgi = "BC5_UNORM" if normal else "BC7_UNORM_SRGB" if color else "BC7_UNORM"
    vk = "BC5_UNORM_BLOCK" if normal else "BC7_SRGB_BLOCK" if color else "BC7_UNORM_BLOCK"
    with tempfile.TemporaryDirectory(dir=scratch) as tmp:
        work = Path(tmp)
        subprocess.run([args.texconv, "-nologo", "-y", "-w", "1024", "-h", "1024",
                        "-m", "0", "-f", dxgi, "-dx10", *(["-srgb"] if color else []),
                        "-o", work, source.resolve()], check=True)
        data = (work / source.with_suffix(".dds").name).read_bytes()
        if data[:4] != b"DDS " or data[84:88] != b"DX10":
            raise ValueError("texconv must write a DX10 DDS")
        height, width = struct.unpack_from("<II", data, 12)
        levels = struct.unpack_from("<I", data, 28)[0]
        offset = 148
        parts = []
        for level in range(levels):
            size = ((max(1, width >> level)+3)//4) * ((max(1, height >> level)+3)//4) * 16
            part = work / f"{level}.raw"
            part.write_bytes(data[offset:offset+size])
            parts.append(part)
            offset += size
        if offset != len(data):
            raise ValueError("Unexpected DDS layout")
        dest = work / "output.ktx2"
        subprocess.run([args.ktx, "create", "--raw", "--format", vk, "--width", str(width),
                        "--height", str(height), "--levels", str(levels), *parts, dest], check=True)
        subprocess.run([args.ktx, "validate", dest], check=True)
        dest.replace(source.with_suffix(".ktx2"))

