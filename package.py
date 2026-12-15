"""Run after build.cmd test. Only the DLL and a Korean guide are distributed."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

root = Path(__file__).resolve().parent
out = root / "build" / "release"
out.mkdir(parents=True, exist_ok=True)
dll = (root / "build" / "ddraw.dll").read_bytes()
pe = unpack_from("<I", dll, 0x3C)[0]
if (dll[:2] != b"MZ" or dll[pe:pe+6] != b"PE\0\0\x4c\x01"
        or unpack_from("<H", dll, pe+24)[0] != 0x10B
        or not unpack_from("<H", dll, pe+22)[0] & 0x2000):
    raise ValueError("Expected a PE32 x86 DLL")

guide = (root / "INSTALL.ko.txt").read_text(encoding="utf-8")
hashes = []
for platform, cpu in [("x64", "x64 기반 프로세서 (Intel 또는 AMD)"),
                      ("arm64", "ARM 기반 프로세서 (예: Snapdragon)")]:
    text = guide.replace("{CPU}", cpu).replace("{DLL_SHA256}", sha256(dll).hexdigest())
    files = {"ddraw.dll": dll, "README.ko.txt": text.replace("\n", "\r\n").encode("utf-8-sig")}
    dest = out / f"hwanse2-compat-windows-{platform}.zip"
    with ZipFile(dest, "w") as archive:
        for name, data in files.items():
            entry = ZipInfo(name)
            entry.create_system = 0
            entry.external_attr = 0x20
            archive.writestr(entry, data, compress_type=ZIP_DEFLATED)
    with ZipFile(dest) as archive:
        if archive.namelist() != list(files) or any(archive.read(k) != v for k, v in files.items()):
            raise ValueError(f"Archive check failed: {dest}")
    hashes.append(f"{sha256(dest.read_bytes()).hexdigest()}  {dest.name}")
(out / "SHA256SUMS.txt").write_bytes(("\n".join(hashes) + "\n").encode("ascii"))
print(*hashes, sep="\n")
