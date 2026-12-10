import hashlib
import importlib.util
import json
from pathlib import Path
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('installer_builder', ROOT / 'scripts/build_installer.py')
builder = importlib.util.module_from_spec(spec)
spec.loader.exec_module(builder)


class InstallerPackageTests(unittest.TestCase):
    def test_package_matches_firmware(self):
        site = ROOT / '_site'
        release = json.loads((site / 'release.json').read_text())
        manifest_path = site / release['manifest']
        manifest = json.loads(manifest_path.read_text())
        self.assertEqual(manifest['builds'][0]['chipFamily'], 'ESP32-S3')
        self.assertTrue(manifest['new_install_prompt_erase'])
        sections = []
        with zipfile.ZipFile(site / release['download']) as archive:
            for part, file in zip(manifest['builds'][0]['parts'], release['files']):
                path = site / file['path']
                self.assertEqual(path, manifest_path.parent / part['path'])
                blob = path.read_bytes()
                self.assertEqual(archive.read(part['path']), blob)
                self.assertEqual(len(blob), file['size'])
                self.assertEqual(hashlib.sha256(blob).hexdigest(), file['sha256'])
                sections.append((part['path'], part['offset'], blob))
        builder.check_spans(sections)
        builder.check_partitions(sections[1][2])
        self.assertEqual(sections[0][2][2:4], bytes((2, 0x2F)))
        self.assertEqual(sections[3][2], (ROOT / '.pio/build/s3/firmware.bin').read_bytes())
        self.assertTrue((site / '.nojekyll').is_file())

    def test_erasure_cannot_reach_settings(self):
        for offset, size in [(0, 0x9001), (0x8000, 4097), (0x290000, 1), (0x28F000, 4097)]:
            with self.subTest(offset=offset, size=size), self.assertRaises(ValueError):
                builder.check_spans([('unsafe.bin', offset, b'\xff' * size)])

    def test_invalid_partition_table(self):
        with self.assertRaises(ValueError):
            builder.check_partitions(b'not a partition table')


if __name__ == '__main__':
    unittest.main()
