"""Optional real Chromium smoke test; requires existing Playwright and Chromium.
Run from any cwd: python tools/check_browser.py. No production dependency.
"""
from pathlib import Path
import sys
import os
import shutil
from threading import Thread
from wsgiref.simple_server import make_server

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'backend'))
from app import create_app
from playwright.sync_api import sync_playwright

with make_server('127.0.0.1', 0, create_app()) as server:
    worker = Thread(target=server.serve_forever, daemon=True)
    worker.start()
    try:
        with sync_playwright() as p:
            executable = os.environ.get('CHROMIUM_PATH') or shutil.which('chromium')
            browser = p.chromium.launch(**({'executable_path': executable} if executable else {}))
            try:
                for width in (1200, 390):
                    page = browser.new_page(viewport={'width': width, 'height': 900})
                    errors = []
                    page.on('pageerror', lambda error: errors.append(str(error)))
                    page.goto(f'http://127.0.0.1:{server.server_port}/install')
                    assert page.locator('#prep-progress').evaluate('(el) => el.value') == 0
                    assert page.locator('#variant').is_disabled()
                    page.select_option('#device', 'lilygo-tlora-pager-lr1121')
                    page.wait_for_function('document.getElementById("release-status").textContent.includes("No published Meshable firmware")')
                    assert page.locator('#firmware-version').is_disabled()
                    assert page.locator('input[type=file]').count() == 0
                    page.locator('details summary').click()
                    for item in ('variant', 'backup', 'recovery', 'cable'):
                        page.check('#'+item)
                    assert page.locator('#prep-progress').evaluate('(el) => el.value') == 5
                    assert page.get_by_role('button', name='Connect & install').is_disabled()
                    assert 'Installation remains locked' in page.locator('#prep-status').inner_text()
                    page.select_option('#device', 'other')
                    assert page.locator('#variant').is_disabled() and not page.locator('#variant').is_checked()
                    assert page.locator('#prep-progress').evaluate('(el) => el.value') == 3
                    assert page.evaluate('document.documentElement.scrollWidth <= window.innerWidth')
                    page.get_by_role('link', name='Advanced: verify a local firmware file (optional)').click()
                    page.locator('#firmware-file').set_input_files({'name':'fixture.bin','mimeType':'application/octet-stream','buffer':b'abc'})
                    expected = 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'
                    page.wait_for_function('(hash) => document.getElementById("computed-sha256").textContent === hash', arg=expected, timeout=5000)
                    page.fill('#expected-sha256', expected)
                    assert 'Checksum matches' in page.locator('#file-status').inner_text()
                    assert page.locator('button').count() == 0
                    assert not errors, errors
                    page.close()
                print('Chromium installer checks passed at desktop and mobile widths.')
            finally:
                browser.close()
    finally:
        server.shutdown()
        worker.join()
