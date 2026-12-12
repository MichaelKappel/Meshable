"""Exercise actual production application loading in the portal test interpreter."""
import runpy
from pathlib import Path

application = runpy.run_path(str(Path(__file__).resolve().parents[1] / 'passenger_wsgi.py'))['application']
