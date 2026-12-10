"""Root Passenger entry point for the complete Meshable project."""
import sys
from pathlib import Path

SITE_ROOT = Path(__file__).resolve().parent
BACKEND = SITE_ROOT / 'backend'
if not (BACKEND / 'app' / '__init__.py').is_file():
    raise RuntimeError('Canonical Meshable backend missing')
# A previous root deployment may have left an app/ directory. Do not import it.
sys.path.insert(0, str(BACKEND))
from app import create_app
application = create_app()
