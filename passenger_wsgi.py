"""Root Passenger entry point for the complete Meshable project."""
from pathlib import Path

SITE_ROOT = Path(__file__).resolve().parent
entry = SITE_ROOT / 'backend' / 'passenger_wsgi.py'
if entry.is_symlink() or not entry.is_file():
    raise RuntimeError('Canonical Meshable backend missing')
namespace = {'__name__': '_meshable_backend_entry', '__file__': str(entry)}
exec(compile(entry.read_bytes(), str(entry), 'exec', dont_inherit=True), namespace)
application = namespace['application']
