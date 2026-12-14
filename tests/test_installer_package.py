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
    def test_both_packages_match_firmware(self):
        site = ROOT / '_site'
        catalog = json.loads((site / 'boards.json').read_text())
        self.assertEqual(catalog['schemaVersion'], 1)
        self.assertEqual({b['id'] for b in catalog['boards']}, {'s3', 'touch-s3'})
        for entry in catalog['boards']:
            board = entry['id']
            with self.subTest(board=board):
                selected = builder.PROFILES[board]
                release = json.loads((site / entry['release']).read_text())
                self.assertEqual(release['boardId'], board)
                self.assertEqual(release['version'], catalog['version'])
                self.assertEqual(release['flashSizeMB'], selected['flash_mb'])
                manifest_path = site / release['manifest']
                manifest = json.loads(manifest_path.read_text())
                self.assertEqual(manifest['builds'][0]['chipFamily'], 'ESP32-S3')
                self.assertEqual(manifest['name'], release['name'])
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
                builder.check_spans(sections, board)
                builder.check_partitions(sections[1][2], board)
                self.assertEqual(sections[0][2][2:4], selected['header'])
                self.assertEqual(sections[3][2], (ROOT / f'.pio/build/{board}/firmware.bin').read_bytes())
                other = 's3' if board == 'touch-s3' else 'touch-s3'
                with self.assertRaises(ValueError):
                    builder.check_partitions(sections[1][2], other)
                if board == 's3':
                    self.assertEqual(json.loads((site / 'release.json').read_text()), release)
        self.assertTrue((site / '.nojekyll').is_file())

    def test_erasure_cannot_reach_either_boards_settings(self):
        for board, selected in builder.PROFILES.items():
            config = selected['config']
            for offset, size in [(0, 0x9001), (0x8000, 4097), (config, 1), (config-4096, 4097), (selected['flash_mb']*0x100000, 1)]:
                with self.subTest(board=board, offset=offset), self.assertRaises(ValueError):
                    builder.check_spans([('unsafe.bin', offset, b'\xff' * size)], board)
            with self.assertRaises(ValueError):
                builder.check_spans([('firmware.bin', 0x10000, b'\xff' * (selected['app_size']+1))], board)

    def test_invalid_partition_table(self):
        for board in builder.PROFILES:
            with self.assertRaises(ValueError):
                builder.check_partitions(b'not a partition table', board)
        with self.assertRaises(ValueError):
            builder.check_spans([], 'unknown')


if __name__ == '__main__':
    unittest.main()
