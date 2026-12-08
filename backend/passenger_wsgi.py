"""Passenger entry point; resolve imports from this application, not the working directory."""
import sys
from pathlib import Path

APP_ROOT = str(Path(__file__).resolve().parent)
sys.path.insert(0, APP_ROOT)

from app import create_app

application = create_app()
