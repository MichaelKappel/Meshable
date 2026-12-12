import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
import source_test_bootstrap


class StartupTests(unittest.TestCase):
    def test_passenger_import_from_foreign_working_directory(self):
        entry = Path(__file__).resolve().parents[1] / 'passenger_wsgi.py'
        script = "import runpy,sys; app=runpy.run_path(sys.argv[1])['application']; assert callable(app)"
        with tempfile.TemporaryDirectory() as cwd:
            result = subprocess.run([sys.executable, '-I', '-c', script, str(entry)], cwd=cwd,
                                    capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_complete_root_entry_uses_canonical_backend(self):
        root = Path(__file__).resolve().parents[2]
        entry = root / 'passenger_wsgi.py'
        script = "import runpy,sys; from pathlib import Path; portal=runpy.run_path(sys.argv[1])['application']; from app.interfaces.diagnostics import site_root; assert site_root()==Path(sys.argv[1]).parent; assert portal.identity['package_match']"
        with tempfile.TemporaryDirectory() as cwd:
            result = subprocess.run([sys.executable, '-I', '-c', script, str(entry)], cwd=cwd,
                                    capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_established_backend_entry_resolves_complete_project(self):
        root = Path(__file__).resolve().parents[2]
        entry = root / 'backend' / 'passenger_wsgi.py'
        script = "import runpy,sys; from pathlib import Path; portal=runpy.run_path(sys.argv[1])['application']; from app.interfaces.diagnostics import site_root; assert site_root()==Path(sys.argv[1]).parent.parent; assert portal.identity['package_match']"
        with tempfile.TemporaryDirectory() as cwd:
            result = subprocess.run([sys.executable, '-I', '-c', script, str(entry)], cwd=cwd,
                                    capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_private_paths_not_served(self):
        from app import create_app
        from wsgiref.util import setup_testing_defaults
        app = create_app()
        for path in ('/.uai/index.uai', '/AGENTS.md', '/passenger_wsgi.py', '/app/__init__.py', '/docs/long-term-memory/index.md', '/agent-file-handoff/Content/.gitkeep'):
            with self.subTest(path=path):
                env = {}
                setup_testing_defaults(env)
                env['PATH_INFO'] = path
                result = []
                body = app(env, lambda status, headers: result.append(status))
                self.assertEqual(result, ['404 Not Found'])
                self.assertEqual(b''.join(body), b'{"error": "not_found"}')
