"""Local development only; not a production HTTP server."""
import argparse
from wsgiref.simple_server import make_server
if __name__ == "__main__":
    from hashlib import sha256 as _source_sha256
    from pathlib import Path as _SourcePath
    _source_root = _SourcePath(__file__).resolve().parent
    _source_bootstrap = _source_root / 'source_bootstrap.py'
    if _source_bootstrap.is_symlink():
        raise RuntimeError('Invalid Meshable source bootstrap')
    _source_raw = _source_bootstrap.read_bytes()
    _source_namespace = {'__name__': '_meshable_source_bootstrap'}
    exec(compile(_source_raw, str(_source_bootstrap), 'exec', dont_inherit=True), _source_namespace)
    _source_namespace['install'](_source_root, _source_sha256(_source_raw).hexdigest())
from app import create_app

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--isolated-preview', action='store_true', help='Explicit backend-only loopback preview; diagnostics disabled')
    args = parser.parse_args()
    app = create_app(isolated_preview=args.isolated_preview)
    def local_app(environ, start_response):
        environ['meshable.local_development'] = True
        return app(environ, start_response)
    with make_server('127.0.0.1', 8000, local_app) as server:
        print('Meshable development portal: http://127.0.0.1:8000', flush=True)
        server.serve_forever()
