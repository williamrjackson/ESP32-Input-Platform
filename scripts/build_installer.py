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


PROFILES = {
    "s3": {"label": "ESP32-S3 Super Mini", "flash_mb": 4,
           "app_size": 0x140000, "app1": 0x150000, "config": 0x290000,
           "header": bytes((2, 0x2F))},
    "touch-s3": {"label": "ES3C35P touchscreen", "flash_mb": 16,
                 "app_size": 0x380000, "app1": 0x390000, "config": 0x710000,
                 "header": bytes((2, 0x4F))},
}


def profile(board):
    if board not in PROFILES:
        raise ValueError(f"Unsupported board: {board}")
    return PROFILES[board]


def check_partitions(blob, board="s3"):
    selected = profile(board)
    actual = {}
    for pos in range(0, len(blob) - 31, 32):
        magic, _, _, offset, size, label, _ = struct.unpack("<HBBII16sI", blob[pos:pos+32])
        if magic != 0x50AA:
            break
        actual[label.rstrip(b"\0").decode()] = (offset, size)
    required = {"nvs": (0x9000, 0x5000), "otadata": (0xE000, 0x2000),
                "app0": (0x10000, selected["app_size"]), "app1": (selected["app1"], selected["app_size"]),
                "inputcfg": (selected["config"], 0x20000)}
    for name, value in required.items():
        if actual.get(name) != value:
            raise ValueError(f"Unexpected {name} partition: {actual.get(name)}")
    spans = sorted(actual.values())
    if any(a + size > b for (a, size), (b, _) in zip(spans, spans[1:])):
        raise ValueError("Overlapping flash partitions")
    if not spans or spans[-1][0] + spans[-1][1] > selected["flash_mb"] * 0x100000:
        raise ValueError("Partition table exceeds selected flash size")


def check_spans(parts, board="s3"):
    selected = profile(board)
    # Sector erasure must not touch either old or new configuration storage.
    protected = ((0x9000, 0xE000), (selected["config"], selected["config"] + 0x20000))
    previous_end = 0
    for name, offset, blob in sorted(parts, key=lambda p: p[1]):
        if not blob or offset % 4096:
            raise ValueError(f"Invalid flash section: {name}")
        end = offset + ((len(blob) + 4095) // 4096) * 4096
        if offset < previous_end or end > selected["flash_mb"] * 0x100000:
            raise ValueError(f"Overlapping/oversized flash section: {name}")
        if any(offset < high and end > low for low, high in protected):
            raise ValueError(f"{name} would erase configuration storage")
        if name == "firmware.bin" and len(blob) > selected["app_size"]:
            raise ValueError("Application exceeds selected app partition")
        previous_end = end


def package(output, build, core, version, board="s3"):
    selected = profile(board)
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,79}", version):
        raise ValueError("Version must be a short filename-safe identifier")
    inputs = {name: build / name for name, _ in PARTS}
    inputs["boot_app0.bin"] = core / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    for path in inputs.values():
        if not path.is_file():
            raise FileNotFoundError(f"Missing build input: {path}")
    app = inputs["firmware.bin"].read_bytes()
    if app[:1] != b"\xe9" or len(app) > selected["app_size"]:
        raise ValueError("Invalid or oversized application image")
    check_partitions(inputs["partitions.bin"].read_bytes(), board)
    identity = b"".join(inputs[name].read_bytes() for name, _ in PARTS) + board.encode()
    build_id = version + "-" + hashlib.sha256(identity).hexdigest()[:12]
    relative = f"firmware/{board}/{build_id}"
    target = output / relative
    target.mkdir(parents=True, exist_ok=True)
    # Patch boot flash parameters once, before publishing. Do not merge the
    # sparse sections into one padded image: that would overwrite legacy NVS.
    subprocess.run([sys.executable, str(core / "packages/tool-esptoolpy/esptool.py"),
                    "--chip", "esp32s3", "merge_bin", "-o", str(target / "bootloader.bin"),
                    "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", f"{selected['flash_mb']}MB",
                    "0x0", str(inputs["bootloader.bin"])], check=True)
    for name, _ in PARTS:
        if name != "bootloader.bin":
            shutil.copyfile(inputs[name], target / name)
    sections = [(name, offset, (target / name).read_bytes()) for name, offset in PARTS]
    check_spans(sections, board)
    if sections[0][2][2:4] != selected["header"]:  # DIO, selected flash size, 80 MHz
        raise ValueError("Bootloader flash header was not patched correctly")
    manifest = {"name": "Input Studio — " + selected["label"], "version": version,
                "new_install_prompt_erase": True, "new_install_improv_wait_time": 0,
                "builds": [{"chipFamily": "ESP32-S3", "parts":
                            [{"path": name, "offset": offset} for name, offset in PARTS]}]}
    (target / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    checksums = "".join(f"{hashlib.sha256(blob).hexdigest()}  {name}\n" for name, _, blob in sections)
    (target / "SHA256SUMS.txt").write_text(checksums, encoding="utf-8")
    archive = f"input-studio-{board}-{build_id}.zip"
    with zipfile.ZipFile(output / archive, "w", zipfile.ZIP_DEFLATED) as z:
        for name in [*(name for name, _ in PARTS), "manifest.json", "SHA256SUMS.txt"]:
            z.write(target / name, name)
    release = {"name": manifest["name"], "boardId": board, "version": version, "chipFamily": "ESP32-S3",
               "flashSizeMB": selected["flash_mb"], "builtAt": datetime.now(timezone.utc).isoformat(),
               "revision": git("rev-parse", "HEAD"),
               "manifest": f"{relative}/manifest.json", "download": archive,
               "checksums": f"{relative}/SHA256SUMS.txt",
               "files": [{"path": f"{relative}/{name}", "offset": offset,
                          "size": len(blob), "sha256": hashlib.sha256(blob).hexdigest()}
                         for name, offset, blob in sections]}
    (target / "release.json").write_text(json.dumps(release, indent=2) + "\n", encoding="utf-8")
    return release


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "_site")
    parser.add_argument("--core-dir", type=Path, default=Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio")))
    parser.add_argument("--version")
    parser.add_argument("--skip-build", action="store_true")
    args = parser.parse_args()
    if not args.skip_build:
        subprocess.run([sys.executable, "-m", "platformio", "run", "-e", "s3", "-e", "touch-s3"], cwd=ROOT, check=True)
    version = args.version or "dev-" + (git("rev-parse", "--short", "HEAD") or "local")
    if not args.version and git("status", "--porcelain"):
        version += "-dirty"
    args.output.mkdir(parents=True, exist_ok=True)
    output = args.output.resolve()
    shutil.copytree(ROOT / "installer", output, dirs_exist_ok=True)
    boards = []
    for board, selected in PROFILES.items():
        release = package(output, ROOT / f".pio/build/{board}", args.core_dir.resolve(), version, board)
        metadata = str(Path(release["manifest"]).with_name("release.json")).replace("\\", "/")
        boards.append({"id": board, "label": selected["label"], "flashSizeMB": selected["flash_mb"], "release": metadata})
        if board == "s3":
            # Preserve the original metadata URL for existing integrations.
            (output / "release.json").write_text(json.dumps(release, indent=2) + "\n", encoding="utf-8")
    catalog = {"schemaVersion": 1, "version": version, "boards": boards}
    (output / "boards.json").write_text(json.dumps(catalog, indent=2) + "\n", encoding="utf-8")
    (output / ".nojekyll").touch()
    print(f"Installer ready: {output} ({version}; {len(boards)} boards)")


if __name__ == "__main__":
    main()
