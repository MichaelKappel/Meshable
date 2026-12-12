"""Capture the on-disk Python generation before importing application modules.

This detects source-generation changes during the interpreter lifetime, not
loaded bytecode authenticity. Restart the worker from verified source.
"""
from hashlib import sha256
from pathlib import Path


def python_generation():
    root = Path(__file__).resolve().parent.parent
    try:
        files = {}
        for p in sorted((root / 'app').rglob('*.py')):
            if p.is_symlink() or not p.is_file() or not p.resolve().is_relative_to(root):
                return None
            files[p.relative_to(root).as_posix()] = sha256(p.read_bytes()).hexdigest()
        return files or None
    except OSError:
        return None


IMPORT_GENERATION = python_generation()
from app.application.catalog import CatalogService
from app.infrastructure.catalog import StaticDeviceRepository
from app.interfaces.http import Portal


def create_app(*, isolated_preview=False) -> Portal:
    return Portal(CatalogService(StaticDeviceRepository()), isolated_preview=isolated_preview)
