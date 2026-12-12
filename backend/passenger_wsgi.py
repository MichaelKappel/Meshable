"""Passenger entry point: compile only the captured canonical application source."""
from hashlib import sha256
from pathlib import Path

APP_ROOT = Path(__file__).resolve().parent
bootstrap = APP_ROOT / 'source_bootstrap.py'
if bootstrap.is_symlink():
    raise RuntimeError('Invalid Meshable source bootstrap')
raw = bootstrap.read_bytes()
namespace = {'__name__': '_meshable_source_bootstrap'}
exec(compile(raw, str(bootstrap), 'exec', dont_inherit=True), namespace)
namespace['install'](APP_ROOT, sha256(raw).hexdigest())
from app import create_app

application = create_app()
