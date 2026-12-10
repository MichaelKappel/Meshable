"""Opt-in local Apache integration; never contacts the deployed site.

Run with MESHABLE_TEST_APACHE=1 on a disposable Linux root test container.
The probe uses real local HTTP instead of production canonical TLS; the app's
production host and TLS selection are separately covered by unit tests.
"""
import http.client
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time
import unittest
from unittest.mock import patch

from app.interfaces import diagnostics as access


@unittest.skipUnless(os.environ.get('MESHABLE_TEST_APACHE') == '1', 'Opt-in isolated Apache integration')
class ApacheProtectionTests(unittest.TestCase):
    def test_real_http_denial_and_recovery(self):
        self.exercise_apache(False)

    def test_full_project_root_denial_and_recovery(self):
        self.exercise_apache(True)

    def exercise_apache(self, full):
        apache = shutil.which('apache2')
        if not apache or os.geteuid() != 0:
            self.fail('Opt-in requires Apache and a disposable root Linux container')
        with tempfile.TemporaryDirectory() as directory:
            base = Path(directory); base.chmod(0o755)
            root = base/'site'
            project = Path(__file__).resolve().parents[2]
            if full:
                shutil.copytree(project, root, ignore=shutil.ignore_patterns('.git','__pycache__','.pytest_cache'))
                (root/'.htaccess').unlink()
                # Simulate the stale root website left by prior overlay deployments.
                (root/'app').mkdir(exist_ok=True)
                (root/'app'/'__init__.py').write_text('raise RuntimeError("stale root app")\n')
                code = "import runpy,sys; app=runpy.run_path(sys.argv[1])['application']; assert app.identity['package_match']; from app.interfaces.diagnostics import site_root; from pathlib import Path; assert site_root()==Path(sys.argv[1]).parent"
                subprocess.run([__import__('sys').executable,'-I','-c',code,str(root/'passenger_wsgi.py')],cwd=base,check=True,timeout=20)
            else:
                root.mkdir(mode=0o755)
            config = base/'httpd.conf'
            with socket.socket() as sock:
                sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
            modules = Path('/usr/lib/apache2/modules')
            config.write_text(f'''ServerRoot "{base}"
PidFile "{base}/httpd.pid"
Listen 127.0.0.1:{port}
ServerName localhost
LoadModule mpm_event_module "{modules}/mod_mpm_event.so"
LoadModule authz_core_module "{modules}/mod_authz_core.so"
LoadModule rewrite_module "{modules}/mod_rewrite.so"
LoadModule dir_module "{modules}/mod_dir.so"
LoadModule autoindex_module "{modules}/mod_autoindex.so"
DirectoryIndex index.html
User www-data
Group www-data
ErrorLog "{base}/error.log"
DocumentRoot "{root}"
<Directory "{root}">
    AllowOverride All
    Require all granted
    Options -Indexes +FollowSymLinks
</Directory>
''')
            server = subprocess.Popen([apache, '-f', str(config), '-DFOREGROUND'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            def probe(url):
                conn = http.client.HTTPConnection('127.0.0.1', port, timeout=2)
                try:
                    conn.request('GET', url)
                    with conn.getresponse() as response:
                        return response.status, response.read(4097)
                finally:
                    conn.close()
            try:
                for _ in range(50):
                    if server.poll() is not None:
                        self.fail('Local Apache exited before readiness')
                    try:
                        probe('/missing'); break
                    except OSError:
                        time.sleep(.05)
                else:
                    self.fail('Local Apache did not start')
                runtime = root/access.AUTO_DIRECTORY
                with patch.object(access,'APP_ROOT',root/'backend' if full else root), patch.object(access,'probe_http',side_effect=probe), patch.dict(os.environ,{},clear=False):
                    os.environ.pop('MESHABLE_ADMIN_DIR',None)
                    # Missing .htaccess: the positive control succeeds but root
                    # private fixture is exposed. No real capability is created.
                    with self.assertRaisesRegex(access.SetupBlocked,'private_http_denial_unverified'):
                        access.provision(str(runtime),refresh_expired=True)
                    self.assertFalse((runtime/access.NAME).exists())
                    rule = (project if full else project/'backend')/'.htaccess'
                    shutil.copyfile(rule, root/'.htaccess')
                    self.assertTrue(access.provision(str(runtime),refresh_expired=True))
                    # This Apache-only server deliberately has no Passenger registration.
                    # The root must fail closed, with actionable text rather than a listing.
                    status, body = probe('/')
                    self.assertEqual(status, 403)
                    self.assertIn(b'hosting-managed Python application registration', body)
                    if not full:
                        (root/'app').mkdir(exist_ok=True)
                        (root/'app'/'sample.py').write_text('harmless source fixture')
                        (root/'requirements.txt').write_text('harmless dependency fixture')
                        for url in ('/app/sample.py', '/requirements.txt'):
                            self.assertEqual(probe(url)[0],403,url)
                    if full:
                        for url in ('/CMakeLists.txt','/.uai/index.uai','/backend/app/interfaces/http.py','/docs/long-term-memory/index.md','/app/__init__.py','/meshable-diagnostics/admin-access.private'):
                            self.assertEqual(probe(url)[0],403,url)
                        self.assertFalse((root/'backend'/access.AUTO_DIRECTORY).exists())
                    with access.locked(runtime) as fd:
                        old,_,_ = access.read_state(fd)
                    self.assertFalse(list(root.glob('meshable-probe-*')))
                    self.assertFalse(list(runtime.glob('meshable-probe-*')))
                    # Actual harmless direct variants exercise Apache, not WSGI.
                    for name in ('sample.private','sample.PRIVATE','sample.private.bak','admin-access.txt'):
                        file = root/name; file.write_text('harmless fixture')
                        self.assertEqual(probe('/'+name)[0],403)
                        file.unlink()
                    (root/'.htaccess').unlink()
                    with self.assertRaisesRegex(access.SetupBlocked,'private_http_denial_unverified'):
                        access.redeem(str(runtime),old)
                    self.assertTrue((runtime/access.PENDING_NAME).is_file())
                    shutil.copyfile(rule,root/'.htaccess')
                    with self.assertRaisesRegex(ValueError,'fresh provisioning'):
                        access.redeem(str(runtime),old)
                    self.assertTrue(access.provision(str(runtime),refresh_expired=True))
                    self.assertFalse(access.redeem(str(runtime),old))
                    with access.locked(runtime) as fd:
                        fresh,_,_ = access.read_state(fd)
                    self.assertTrue(access.redeem(str(runtime),fresh))
                    self.assertFalse(access.redeem(str(runtime),fresh))
            finally:
                server.terminate()
                try:
                    server.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    server.kill(); server.wait()
