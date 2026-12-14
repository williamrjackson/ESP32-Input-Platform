# Input Studio web installer

Static installer for the **ESP32-S3 Super Mini (4 MB)** and **ES3C35P touchscreen (16 MB)** powered by **ESP Web Tools 10.1.1** and Web Serial. This source directory does not contain firmware: publish the generated `_site/` directory, not `installer/` alone.

## Build locally

From the repository root, using a Python environment with PlatformIO installed:

```sh
python -m pip install platformio==6.1.18
python scripts/build_installer.py
node tests/installer.test.mjs
python -m unittest discover -s tests -p 'test_installer_package.py'
python -m http.server 8765 --bind 127.0.0.1 --directory _site
```

Open http://localhost:8765/ in a Web Serial browser (desktop Chrome/Edge recommended). Loading the page never requests USB access. A visitor must click Connect and choose a port. Select the exact board before connecting. Use `?board=touch-s3` to preselect the touchscreen. Other display boards require their own driver and pin profile. To package existing builds of both targets, use `--skip-build`. To label a release, use `--version v1.0.0`. If PlatformIO is stored somewhere else, use `--core-dir PATH` or set `PLATFORMIO_CORE_DIR`. Avoid Python's Windows `.mjs` MIME mapping when adding scripts; the installer uses `.js` modules for portable static hosting.

`_site/` contains the page, `boards.json`, and separate versioned packages under `firmware/s3/` and `firmware/touch-s3/`. Each package has release metadata, a manifest, SHA-256 checksums and a downloadable firmware ZIP. Root `release.json` remains a Super Mini alias for older clients. Relative paths allow the whole folder to be hosted at any URL prefix. ESP Web Tools loads from its pinned unpkg URL, so an Internet connection is required to load that library. No Improv Wi-Fi provisioning is implemented; connect to the board's own AP to configure inputs after flashing.

## Publish this repository through GitHub Pages

The included `.github/workflows/installer.yml` builds both firmware targets and the page together. Deployment waits for both builds, firmware tests, touchscreen LVGL tests and installer checks.

1. Commit and push the firmware changes, installer, scripts, tests and workflow to `williamrjackson/ESP32-Input-Platform`.
2. In that repository, choose **Settings → Pages → Build and deployment → Source → GitHub Actions**. Enable Actions if the repository has them disabled.
3. Push to `master` or `main`, or run **Build and publish web installer** manually from the Actions tab. Local commits do not trigger GitHub Actions until pushed.
4. Once the deploy job succeeds, open **https://williamrjackson.github.io/ESP32-Input-Platform/**.

Pull requests build and test without deploying. `v*` tags also trigger a build/deploy with the tag as the displayed version; ensure the `github-pages` environment allows the branch/tag you use. Branch builds display `dev-<commit>` versions. The workflow uploads a portable installer artifact as well as the Pages artifact, and needs no personal access token. The build job has read access; only the deploy job has `pages: write` and `id-token: write`.

To host within the existing `williamrjackson.github.io` repository instead, copy **the contents of `_site/`** into a dedicated folder such as `input-studio/` in that site's published source. It will then run at `/input-studio/`. Do not put another folder at `/ESP32-Input-Platform/` in that repository while also publishing this project's Pages site at the same path. Copy all generated files together, including `boards.json`, `release.json`, `firmware/` and both firmware ZIPs.

## Firmware and settings preservation

The manifest lists four separate flash regions: bootloader at `0x0`, partition table at `0x8000`, OTA initialization at `0xe000`, and application at `0x10000`. The bootloader header is patched for DIO/80 MHz with the selected board�s flash size before publishing. The packaging script checks sector-rounded writes against both the legacy NVS region (`0x9000–0xdfff`) and the new configuration region (`0x290000–0x2affff`). The default NVS and app offsets remain unchanged.

The install dialog offers an **Erase device** checkbox. Keep it unchecked to retain configurations when updating the same board profile. Switching profiles has a different partition layout and is outside this preservation guarantee. Selecting it erases the whole flash, including saved settings. Export JSON before installing. The firmware migrates valid older settings on first boot; invalid old GPA7/GPB7 input assignments must be corrected first. Unrelated third-party firmware or partition layouts are outside this preservation guarantee.

There is deliberately no single padded factory image in the default install path: padding across gaps could erase the old NVS even when a user chooses not to erase the device. The downloadable ZIP contains the same sparse sections, manifest and checksums.

The page checks target, offsets, file lengths and SHA-256 digests before enabling Connect. ESP Web Tools then selects the ESP32-S3 build by chip family. It does not certify a particular board's flash size, pinout or wiring; select the matching documented Super Mini or ES3C35P model. The selector is locked while the install dialog is open. Files and manifests are served from the same origin to avoid CORS requirements. The hashes detect packaging/transfer mismatches; they are not an independent firmware signature.

## Browser and board smoke test

1. Switch between both board choices over HTTPS; check that target, compatibility guidance, Connect label and downloads update. Confirm the exact model before connecting.
2. Confirm an unsupported browser shows guidance and does not offer flashing.
3. Export the board's existing JSON. Close Unity and serial monitors before connecting.
4. If connection fails, hold BOOT, tap RESET, release BOOT, then select the bootloader's port.
5. Install with Erase device unchecked; keep USB connected until completion. For Super Mini, tap RESET normally if the application does not start automatically. For ES3C35P, disconnect all USB/battery power and reconnect with BOOT released to reset the display.
6. Verify USB keyboard/serial enumeration, `status`, and retained configuration. The port number may change.
7. Join **Input Studio**, password **configure-me**, and verify the web configuration page. Restore an exported configuration if needed.

iOS can configure the running board over Wi-Fi but cannot use this Web Serial installer in Safari. Browser-based physical flashing remains a manual hardware acceptance test; automated tests do not open USB ports or flash devices.
