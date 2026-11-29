"""Tests for the checks before a release can be queued."""

from contextlib import contextmanager
import hashlib
import io
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import client


@contextmanager
def serve(data):
    yield io.BytesIO(data)


class PackageTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        state = patch.object(client, 'DATA', self.root / 'updates')
        state.start()
        self.addCleanup(state.stop)

    def bundle(self, name):
        buffer = io.BytesIO()
        with tarfile.open(fileobj=buffer, mode='w:gz') as archive:
            member = tarfile.TarInfo(name)
            data = b'session'
            member.size = len(data)
            archive.addfile(member, io.BytesIO(data))
        return buffer.getvalue()

    def metadata(self, data):
        return {'size': len(data), 'sha256': hashlib.sha256(data).hexdigest()}

    def test_bad_hash_leaves_no_package(self):
        data = self.bundle('desktop/file')
        with patch.object(client, 'download', lambda *_: serve(data)):
            with self.assertRaisesRegex(ValueError, 'checksum'):
                client.unpack(self.metadata(bytes(len(data))), {}, 'desktop')
        self.assertFalse(list((client.DATA / 'desktop').glob('*/')))

    def test_reject_tar_escape(self):
        data = self.bundle('../outside')
        with patch.object(client, 'download', lambda *_: serve(data)):
            with self.assertRaises(tarfile.FilterError):
                client.unpack(self.metadata(data), {}, 'desktop')
        self.assertFalse((client.DATA / 'desktop/outside').exists())

    def test_cache_published_only_after_verification(self):
        data = self.bundle('desktop/session/supervisor.py')
        with patch.object(client, 'download', lambda *_: serve(data)):
            tree = client.unpack(self.metadata(data), {}, 'desktop')
        self.assertEqual((tree / 'session/supervisor.py').read_text(), 'session')
        with patch.object(client, 'download', side_effect=AssertionError):
            self.assertEqual(client.unpack(self.metadata(data), {}, 'desktop'), tree)

    def test_local_wine_requires_both_matching_inputs(self):
        runtime = self.root / 'wine-install'
        checkout = self.root / 'repo'
        runtime.mkdir()
        (checkout / 'wine').mkdir(parents=True)
        (runtime / 'win4wine-patches').write_text('patches\n')
        recipe = b'pinned source'
        (checkout / 'wine/upstream.env').write_bytes(recipe)
        current = {'wine': str(runtime / 'bin/wine'), 'root': str(checkout), 'wine_build': None}
        update = {'wine_patches': 'patches', 'wine_source': hashlib.sha256(recipe).hexdigest()}
        self.assertTrue(client.wine_reusable(current, update))
        update['wine_source'] = 'other source'
        self.assertFalse(client.wine_reusable(current, update))

    def test_prepare_rejects_release_changed_since_preview(self):
        with (patch.object(client, 'settings', return_value={}),
              patch.object(client, 'catalog_identity', return_value=[]),
              patch.object(client, 'check', return_value={'desktop': {'sha256': 'new'}})):
            with self.assertRaisesRegex(ValueError, 'available update changed'):
                client.prepare(expected_desktop='previewed')

    def test_catalog_transport(self):
        self.assertTrue(client.allowed('https://updates.example/pilot'))
        self.assertTrue(client.allowed('http://127.0.0.1:8000'))
        self.assertFalse(client.allowed('http://updates.example/pilot'))
        self.assertFalse(client.allowed('https://updates.example@other.example'))
