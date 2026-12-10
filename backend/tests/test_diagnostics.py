import base64
from concurrent.futures import ThreadPoolExecutor
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from wsgiref.util import setup_testing_defaults

from app import create_app
from app.application import diagnostic_report as reports
from app.interfaces import diagnostics as access
from app.interfaces.admin import verifier


@unittest.skipUnless(os.name == 'posix', 'Requires POSIX private filesystem')
class DiagnosticsTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(); self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)/'diagnostics'
        self.admin = Path(self.tmp.name)/'owner'; self.admin.mkdir(mode=0o700)
        self.value = 'x'*48
        cfg = self.admin/'admin.json'
        cfg.write_text(json.dumps(dict(schema=1,salt='ab'*16,verifier=verifier(self.value,bytes.fromhex('ab'*16)))))
        cfg.chmod(0o600)
        env = patch.dict(os.environ, {'MESHABLE_DIAGNOSTICS_DIR':str(self.base), 'MESHABLE_DIAGNOSTICS_QUERY_REVIEWED':'1',
                                     'MESHABLE_DIAGNOSTICS_GITHUB':'0', 'MESHABLE_ADMIN_DIR':str(self.admin)})
        env.start(); self.addCleanup(env.stop)
        access.provision(str(self.base)); self.file = self.base/access.NAME
        self.app = create_app()

    def query(self):
        return self.file.read_text().splitlines()[1].split('?',1)[1]

    def request(self, query='', path=access.PATH, method='GET', scheme='https', host='meshable.org', owner=False, **extra):
        env={}; setup_testing_defaults(env)
        env.update(PATH_INFO=path, QUERY_STRING=query, REQUEST_METHOD=method, HTTP_HOST=host,
                   REMOTE_ADDR='192.0.2.10', **{'wsgi.url_scheme':scheme, 'wsgi.input':io.BytesIO()})
        if owner:
            env['HTTP_AUTHORIZATION']='Basic '+base64.b64encode(('admin:'+self.value).encode()).decode()
        env.update(extra); response=[]
        body=b''.join(self.app(env,lambda status, headers: response.extend((status,dict(headers)))))
        return response[0],response[1],body

    def test_single_request_rotation_and_headers(self):
        old=self.query(); before=self.file.read_bytes()
        status, headers, body=self.request(old)
        self.assertEqual(status,'200 OK'); result=json.loads(body)
        self.assertEqual(result['scope'],'one read-only diagnostic report')
        self.assertTrue(result['all_local_checks_pass']); self.assertEqual(len(result['checks']),10)
        self.assertFalse(result['flashing_enabled']); self.assertEqual(result['github'],{'state':'not_enabled'})
        self.assertNotIn(old[6:].encode(),body); self.assertNotIn(str(self.base).encode(),body)
        self.assertNotIn('Set-Cookie',headers); self.assertNotIn('Location',headers)
        self.assertEqual(headers['Cache-Control'],'no-store'); self.assertEqual(headers['Referrer-Policy'],'no-referrer')
        self.assertIn("default-src 'none'",headers['Content-Security-Policy'])
        self.assertNotEqual(before,self.file.read_bytes()); self.assertEqual(self.file.stat().st_mode&0o777,0o600)
        self.assertEqual(self.request(old)[0],'403 Forbidden')
        self.assertEqual(self.request(self.query())[0],'200 OK')

    def test_unauthorized_does_not_rotate(self):
        good=self.query(); original=self.file.read_bytes()
        for bad in ('', 'token='+'0'*64, good+'&token='+'0'*64, good+'&x=1', good.replace('token','%74oken'),good.upper(),good+'%00'):
            self.assertEqual(self.request(bad)[0],'403 Forbidden')
        for method in ('HEAD','POST','OPTIONS'):
            self.assertEqual(self.request(good,method=method)[0],'405 Method Not Allowed')
        for host in ('evil.example','meshable.org:443','www.meshable.org'):
            self.assertEqual(self.request(good,host=host)[0],'403 Forbidden')
        self.assertEqual(self.request(good,scheme='http',HTTP_X_FORWARDED_PROTO='https')[0],'403 Forbidden')
        self.assertEqual(self.request(good,HTTP_SEC_PURPOSE='prefetch')[0],'403 Forbidden')
        self.assertEqual(self.file.read_bytes(),original)

    def test_scope_and_owner_access(self):
        good=self.query(); original=self.file.read_bytes()
        for path in ('/admin','/admin/api/diagnostics','/admin/api/candidates','/admin/api/bundles','/admin/download/candidate.zip','/admin/access/'):
            self.assertEqual(self.request(good,path=path)[0],'401 Unauthorized')
        self.assertEqual(self.request(good,path='/admin/api/candidates',method='POST')[0],'401 Unauthorized')
        self.assertEqual(self.request(path='/admin-access.txt')[0],'404 Not Found')
        self.assertEqual(self.request(path='/admin/api/diagnostics',owner=True)[0],'200 OK')
        self.assertEqual(self.request(path='/admin/api/diagnostics',owner=True,method='POST')[0],'404 Not Found')
        self.assertEqual(self.file.read_bytes(),original)
        self.assertIn(b'Meshable Admin Control Center',self.request(path='/admin',owner=True)[2])
        self.assertEqual(json.loads(self.request(path='/api/v1/releases')[2]),{'releases':[],'flashing_enabled':False})

    def test_disabled_or_missing_state(self):
        good=self.query()
        with patch.dict(os.environ,{'MESHABLE_DIAGNOSTICS_QUERY_REVIEWED':'0'}):
            self.assertEqual(self.request(good)[0],'503 Service Unavailable')
        self.file.unlink(); self.assertEqual(self.request(good)[0],'503 Service Unavailable')
        self.assertFalse(self.file.exists())

    def test_expiry_and_refresh(self):
        with access.locked(self.base) as fd:
            _, issued, expires=access.read_state(fd)
        good=self.query(); old=self.file.read_bytes()
        with patch.object(access.time,'time',return_value=expires):
            self.assertEqual(self.request(good)[0],'403 Forbidden')
            self.assertEqual(self.file.read_bytes(),old)
            self.assertTrue(access.provision(str(self.base),refresh_expired=True))
            self.assertFalse(access.provision(str(self.base),refresh_expired=True))
            self.assertEqual(self.request(good)[0],'403 Forbidden')
            self.assertEqual(self.request(self.query())[0],'200 OK')
        with patch.object(access.time,'time',return_value=issued-1):
            self.assertEqual(self.request(self.query())[0],'403 Forbidden')

    def test_file_identity_and_permissions(self):
        good=self.query(); original=self.file.read_bytes()
        self.file.chmod(0o644); self.assertEqual(self.request(good)[0],'503 Service Unavailable')
        self.file.chmod(0o600); self.base.chmod(0o755)
        self.assertEqual(self.request(good)[0],'503 Service Unavailable'); self.base.chmod(0o700)
        other=self.base/'other'; os.link(self.file,other)
        self.assertEqual(self.request(good)[0],'503 Service Unavailable'); other.unlink()
        self.file.rename(other); self.file.symlink_to(other)
        self.assertEqual(self.request(good)[0],'503 Service Unavailable')
        self.file.unlink(); other.rename(self.file)
        self.assertEqual(self.file.read_bytes(),original)
        self.assertEqual(self.request(good)[0],'200 OK')

    def test_concurrent_requests_one_winner(self):
        good=self.query()
        with ThreadPoolExecutor(max_workers=8) as pool:
            statuses=list(pool.map(lambda _: self.request(good)[0],range(12)))
        self.assertEqual(statuses.count('200 OK'),1)
        self.assertTrue(set(statuses)<={'200 OK','403 Forbidden','503 Service Unavailable'})

    def test_cross_process_lock_and_cli_refresh(self):
        script=Path(__file__).resolve().parents[1]/'setup_diagnostics.py'
        good=self.query(); original=self.file.read_bytes()
        with access.locked(self.base):
            proc=subprocess.run([sys.executable,str(script),str(self.base),'--rotate'],capture_output=True,timeout=10)
            self.assertNotEqual(proc.returncode,0); self.assertNotIn(good[6:].encode(),proc.stderr)
        proc=subprocess.run([sys.executable,str(script),str(self.base),'--rotate'],capture_output=True,timeout=10)
        self.assertEqual(proc.returncode,0); self.assertNotEqual(self.file.read_bytes(),original)
        self.assertNotIn(self.query()[6:].encode(),proc.stdout)
        self.assertEqual(self.request(good)[0],'403 Forbidden')

    def test_uncertain_rotation_no_report(self):
        good=self.query()
        with patch.object(access.os,'replace',side_effect=OSError('synthetic')):
            self.assertEqual(self.request(good)[0],'503 Service Unavailable')
        self.assertEqual(self.query(),good)
        self.assertEqual(self.request(good)[0],'200 OK')

    def test_report_failure_consumes(self):
        good=self.query()
        with patch.object(reports,'smoke',side_effect=RuntimeError('synthetic private exception')):
            status,_,body=self.request(good)
        self.assertEqual(status,'503 Service Unavailable'); self.assertNotIn(b'synthetic private exception',body)
        self.assertEqual(self.request(good)[0],'403 Forbidden')

    def test_private_path_rejects_source_and_candidate_directory(self):
        for path in (access.APP_ROOT,access.APP_ROOT.parent,self.admin,self.admin/'sub',Path('relative')):
            with self.assertRaises(ValueError): access.private_path(str(path))

    def test_drift_is_not_reported_as_pass(self):
        with patch.object(reports,'public_identity',return_value={'project_version':self.app.identity['project_version'],'build_id':'unavailable','package_match':False}):
            obj=json.loads(self.request(self.query())[2])
        self.assertFalse(obj['checks']['deployment_files_match']); self.assertFalse(obj['all_local_checks_pass'])


class GithubReportTests(unittest.TestCase):
    def test_opt_in_and_allowlist(self):
        with patch.dict(os.environ,{'MESHABLE_DIAGNOSTICS_GITHUB':'0'}), patch.object(reports,'public_json') as fetch:
            self.assertEqual(reports.github_status(),{'state':'not_enabled'}); fetch.assert_not_called()
        data={'workflow_runs':[{'id':123,'head_sha':'a'*40,'status':'completed','conclusion':'failure','private':'DO NOT RETURN'}]}
        with patch.dict(os.environ,{'MESHABLE_DIAGNOSTICS_GITHUB':'1'}), patch.object(reports,'public_json',side_effect=[{'sha':'b'*40},data]):
            result=reports.github_status()
        self.assertEqual(result['latest_run'],{'id':123,'head_commit':'a'*40,'matches_main':False,'status':'completed','conclusion':'failure'})
        self.assertNotIn('private',str(result))

    def test_failure_and_malformed_response(self):
        with patch.dict(os.environ,{'MESHABLE_DIAGNOSTICS_GITHUB':'1'}):
            for outcome in (OSError('synthetic'), {'sha':'bad'}, None):
                with patch.object(reports,'public_json',side_effect=[outcome]):
                    self.assertEqual(reports.github_status(),{'state':'unavailable'})
            with self.assertRaises(ValueError): reports.public_json('/unexpected')
