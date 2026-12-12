"""Scoped, source-only application generation for trusted Meshable entry scripts.

Entry scripts execute this file's source explicitly, never import its cache.
This is cooperative deployment integrity, not hostile-host attestation.
"""
from hashlib import sha256
from importlib.abc import MetaPathFinder, Loader
from importlib.util import spec_from_loader
from pathlib import Path
from types import MappingProxyType
import sys


class SourceGeneration(MetaPathFinder, Loader):
    def __init__(self, root, bootstrap_digest):
        self.root = Path(root).resolve()
        paths = self.root / 'app'
        if paths.is_symlink() or not paths.is_dir():
            raise RuntimeError('Invalid Meshable application source directory')
        modules = {}
        digests = {'source_bootstrap.py': bootstrap_digest}
        for path in sorted(paths.rglob('*')):
            if '__pycache__' in path.relative_to(paths).parts:
                continue
            if path.is_symlink():
                raise RuntimeError('Symbolic link in application source')
            if not path.is_file() or path.suffix != '.py':
                continue
            rel = path.relative_to(self.root)
            package = path.name == '__init__.py'
            parts = rel.parts[:-1] if package else (*rel.parts[:-1], path.stem)
            name = '.'.join(parts)
            if not all(part.isidentifier() for part in parts) or name in modules:
                raise RuntimeError('Ambiguous application module')
            raw = path.read_bytes()
            # Compile every source before installing the finder, including lazy modules.
            code = compile(raw, str(path), 'exec', dont_inherit=True)
            modules[name] = (path, package, code)
            digests[rel.as_posix()] = sha256(raw).hexdigest()
        if 'app' not in modules or not modules['app'][1]:
            raise RuntimeError('Missing application package')
        self.modules = MappingProxyType(modules)
        self.source_digests = MappingProxyType(digests)

    def find_spec(self, fullname, path=None, target=None):
        if fullname != 'app' and not fullname.startswith('app.'):
            return None
        if target is not None or fullname not in self.modules:
            raise ImportError('Application module unavailable in source generation')
        file, package, _ = self.modules[fullname]
        spec = spec_from_loader(fullname, self, origin=str(file), is_package=package)
        spec.has_location = True
        if package:
            spec.submodule_search_locations = [str(file.parent)]
        return spec

    def create_module(self, spec):
        return None

    def exec_module(self, module):
        _, _, code = self.modules[module.__name__]
        exec(code, module.__dict__)


def install(root, bootstrap_digest):
    if any(name == 'app' or name.startswith('app.') for name in sys.modules):
        raise RuntimeError('Application already imported; restart with a fresh interpreter')
    generation = SourceGeneration(root, bootstrap_digest)
    sys.meta_path.insert(0, generation)
    return generation
