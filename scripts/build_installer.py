"""Build a portable GitHub Pages installer. No serial port is opened."""
from __future__ import annotations
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PARTS = (("bootloader.bin", 0), ("partitions.bin", 0x8000),
         ("boot_app0.bin", 0xE000), ("firmware.bin", 0x10000))


def git(*args):
    result = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)
    return result.stdout.strip() if result.returncode == 0 else ""


def check_partitions(blob):
    actual = {}
    for pos in range(0, len(blob) - 31, 32):
        magic, _, _, offset, size, label, _ = struct.unpack("<HBBII16sI", blob[pos:pos+32])
        if magic != 0x50AA:
            break
        actual[label.rstrip(b"\0").decode()] = (offset, size)
    required = {"nvs": (0x9000, 0x5000), "otadata": (0xE000, 0x2000),
                "app0": (0x10000, 0x140000), "app1": (0x150000, 0x140000),
                "inputcfg": (0x290000, 0x20000)}
    for name, value in required.items():
        if actual.get(name) != value:
            raise ValueError(f"Unexpected {name} partition: {actual.get(name)}")
    spans = sorted(actual.values())
    if any(a + size > b for (a, size), (b, _) in zip(spans, spans[1:])):
        raise ValueError("Overlapping flash partitions")
    if not spans or spans[-1][0] + spans[-1][1] > 0x400000:
        raise ValueError("Partition table exceeds 4 MB")


def check_spans(parts):
    # Sector erasure must not touch either old or new configuration storage.
    protected = ((0x9000, 0xE000), (0x290000, 0x2B0000))
    previous_end = 0
    for name, offset, blob in sorted(parts, key=lambda p: p[1]):
        if not blob or offset % 4096:
            raise ValueError(f"Invalid flash section: {name}")
        end = offset + ((len(blob) + 4095) // 4096) * 4096
        if offset < previous_end or end > 0x400000:
            raise ValueError(f"Overlapping/oversized flash section: {name}")
        if any(offset < high and end > low for low, high in protected):
            raise ValueError(f"{name} would erase configuration storage")
        previous_end = end


def package(output, build, core, version):
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,79}", version):
        raise ValueError("Version must be a short filename-safe identifier")
    inputs = {name: build / name for name, _ in PARTS}
    inputs["boot_app0.bin"] = core / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    for path in inputs.values():
        if not path.is_file():
            raise FileNotFoundError(f"Missing build input: {path}")
    app = inputs["firmware.bin"].read_bytes()
    if app[:1] != b"\xe9" or len(app) > 0x140000:
        raise ValueError("Invalid or oversized application image")
    check_partitions(inputs["partitions.bin"].read_bytes())
    build_id = version + "-" + hashlib.sha256(app).hexdigest()[:12]
    target = output / "firmware" / build_id
    target.mkdir(parents=True, exist_ok=True)
    # Patch boot flash parameters once, before publishing. Do not merge the
    # sparse sections into one padded image: that would overwrite legacy NVS.
    subprocess.run([sys.executable, str(core / "packages/tool-esptoolpy/esptool.py"),
                    "--chip", "esp32s3", "merge_bin", "-o", str(target / "bootloader.bin"),
                    "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "4MB",
                    "0x0", str(inputs["bootloader.bin"])], check=True)
    for name, _ in PARTS:
        if name != "bootloader.bin":
            shutil.copyfile(inputs[name], target / name)
    sections = [(name, offset, (target / name).read_bytes()) for name, offset in PARTS]
    check_spans(sections)
    if sections[0][2][2:4] != bytes((2, 0x2F)):  # DIO, 4 MB, 80 MHz
        raise ValueError("Bootloader flash header was not patched correctly")
    manifest = {"name": "Input Studio", "version": version,
                "new_install_prompt_erase": True, "new_install_improv_wait_time": 0,
                "builds": [{"chipFamily": "ESP32-S3", "parts":
                            [{"path": name, "offset": offset} for name, offset in PARTS]}]}
    (target / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    checksums = "".join(f"{hashlib.sha256(blob).hexdigest()}  {name}\n" for name, _, blob in sections)
    (target / "SHA256SUMS.txt").write_text(checksums, encoding="utf-8")
    archive = f"input-studio-{build_id}.zip"
    with zipfile.ZipFile(output / archive, "w", zipfile.ZIP_DEFLATED) as z:
        for name in [*(name for name, _ in PARTS), "manifest.json", "SHA256SUMS.txt"]:
            z.write(target / name, name)
    release = {"name": "Input Studio", "version": version, "chipFamily": "ESP32-S3",
               "flashSizeMB": 4, "builtAt": datetime.now(timezone.utc).isoformat(),
               "revision": git("rev-parse", "HEAD"),
               "manifest": f"firmware/{build_id}/manifest.json", "download": archive,
               "checksums": f"firmware/{build_id}/SHA256SUMS.txt",
               "files": [{"path": f"firmware/{build_id}/{name}", "offset": offset,
                          "size": len(blob), "sha256": hashlib.sha256(blob).hexdigest()}
                         for name, offset, blob in sections]}
    shutil.copytree(ROOT / "installer", output, dirs_exist_ok=True)
    (output / "release.json").write_text(json.dumps(release, indent=2) + "\n", encoding="utf-8")
    (output / ".nojekyll").touch()
    return release


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "_site")
    parser.add_argument("--core-dir", type=Path, default=Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio")))
    parser.add_argument("--version")
    parser.add_argument("--skip-build", action="store_true")
    args = parser.parse_args()
    if not args.skip_build:
        subprocess.run([sys.executable, "-m", "platformio", "run", "-e", "s3"], cwd=ROOT, check=True)
    version = args.version or "dev-" + (git("rev-parse", "--short", "HEAD") or "local")
    if not args.version and git("status", "--porcelain"):
        version += "-dirty"
    args.output.mkdir(parents=True, exist_ok=True)
    release = package(args.output.resolve(), ROOT / ".pio/build/s3", args.core_dir.resolve(), version)
    print(f"Installer ready: {args.output.resolve()} ({release['version']})")


if __name__ == "__main__":
    main()
