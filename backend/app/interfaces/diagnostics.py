"""Single-use diagnostic capability. Never grants candidate or release authority.

POSIX local filesystem only. Hosting must separately protect URL query logs,
private directory reachability, TLS, caching, rate limits and clock accuracy.
"""
from contextlib import contextmanager
from datetime import datetime, timezone
import hmac
import json
import os
from pathlib import Path
import re
import secrets
import stat
import time

from app.interfaces.admin import APP_ROOT

PATH = '/admin/access'
ORIGIN = 'https://meshable.org'
NAME = 'admin-access.private'
LEGACY_NAME = 'admin-access.txt'
TTL = 900
AUTO_DIRECTORY = 'meshable-diagnostics'
REVIEW_NAME = 'query-reviewed.private'
REVIEW_CONTENT = b'meshable-diagnostics-query-reviewed-v1\n'
TOKEN = re.compile(r'[0-9a-f]{64}')
STATE = re.compile(r'Meshable read-only diagnostics\nURL: https://meshable\.org/admin/access\?token=([0-9a-f]{64})\nIssued: ([0-9]{1,12})\nExpires: ([0-9]{1,12})\nExpires UTC: ([^\n]{1,40})\n')


def private_path(value):
    if os.name != 'posix' or not value:
        raise ValueError('Private POSIX directory required')
    path = Path(value)
    project = APP_ROOT.parent if (APP_ROOT.parent/'.uai').is_dir() else APP_ROOT
    if not path.is_absolute() or path.resolve() != path or path.is_relative_to(project) or project.is_relative_to(path):
        raise ValueError('Use separate private directory outside source and document roots')
    admin = os.environ.get('MESHABLE_ADMIN_DIR')
    if admin:
        other = Path(admin).resolve()
        if path.is_relative_to(other) or other.is_relative_to(path):
            raise ValueError('Diagnostics and candidate directories must be separate')
    return path



def account_home():
    # Do not trust HOME, a request header, cwd, or a root/service account.
    import pwd
    uid = os.geteuid()
    if uid == 0:
        raise ValueError('Automatic setup requires an unprivileged hosting account')
    home = Path(pwd.getpwuid(uid).pw_dir)
    info = home.stat(follow_symlinks=False)
    if (not home.is_absolute() or home.resolve(strict=True) != home
            or not stat.S_ISDIR(info.st_mode) or info.st_uid != uid
            or info.st_mode & 0o022):
        raise ValueError('Account home is not suitable')
    return home


def disjoint(left, right):
    return not (left.is_relative_to(right) or right.is_relative_to(left))


def automatic_path(env):
    if os.name != 'posix':
        raise ValueError('Private POSIX filesystem required')
    home = account_home()
    # DOCUMENT_ROOT is a server-supplied WSGI/CGI value, never HTTP_*.
    raw = env.get('DOCUMENT_ROOT')
    if not raw or not Path(raw).is_absolute():
        raise ValueError('Server document root unavailable')
    docroot = Path(raw).resolve(strict=True)
    if (not docroot.is_dir() or docroot == home or not docroot.is_relative_to(home)
            or APP_ROOT == home or not APP_ROOT.is_relative_to(home)):
        raise ValueError('Hosting root layout not established')
    path = private_path(str(home / AUTO_DIRECTORY))
    if not disjoint(path, docroot):
        raise ValueError('Private directory overlaps document root')
    for name in ('public_html', 'www', 'htdocs', 'httpdocs', 'public', 'domains'):
        other = home / name
        if not disjoint(path, other.resolve()):
            raise ValueError('Private directory overlaps conventional web root')
    return path


def reviewed_file(fd):
    # An explicit owner assertion, not automatic certification of upstream logs.
    try:
        file = os.open(REVIEW_NAME, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=fd)
    except FileNotFoundError:
        return False
    with os.fdopen(file, 'rb') as stream:
        info = os.fstat(stream.fileno())
        if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.geteuid()
                or info.st_nlink != 1 or stat.S_IMODE(info.st_mode) not in (0o600, 0o644)
                or info.st_size != len(REVIEW_CONTENT)):
            return False
        return stream.read(len(REVIEW_CONTENT)+1) == REVIEW_CONTENT


def canonical(env):
    return env.get('wsgi.url_scheme') == 'https' and env.get('HTTP_HOST') == 'meshable.org'


def automatic_refresh(env):
    """First ordinary visit provisions; later visits refresh only expired state.

    No timers, shell, cron, network, or writes on capability redemption failures.
    An explicit legacy directory retains its existing provisioning contract.
    """
    if (not canonical(env) or env.get('REQUEST_METHOD') != 'GET' or env.get('QUERY_STRING')
            or env.get('HTTP_SEC_PURPOSE') or env.get('HTTP_PURPOSE') or env.get('HTTP_X_MOZ')
            or 'MESHABLE_DIAGNOSTICS_DIR' in os.environ
            or os.environ.get('MESHABLE_DIAGNOSTICS_AUTO') == '0'):
        return 'not_attempted'
    try:
        path = automatic_path(env)
        provision(str(path), refresh_expired=True)
        with locked(path) as fd:
            enabled = os.environ.get('MESHABLE_DIAGNOSTICS_QUERY_REVIEWED')
            return 'ready' if enabled == '1' or (enabled is None and reviewed_file(fd)) else 'review_required'
    except (OSError, ValueError, UnicodeError, OverflowError, KeyError, ImportError, RuntimeError, TypeError):
        return 'unavailable'

def check_dir(fd, path):
    actual = os.fstat(fd)
    current = path.stat(follow_symlinks=False)
    if (not stat.S_ISDIR(actual.st_mode) or stat.S_IMODE(actual.st_mode) != 0o700
            or actual.st_uid != os.geteuid() or path.resolve() != path
            or (actual.st_dev, actual.st_ino) != (current.st_dev, current.st_ino)):
        raise ValueError('Private diagnostics directory invalid or changed')


@contextmanager
def locked(path):
    # Nonblocking process-wide filesystem lock; no mutable lockfile to replace.
    import fcntl
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        check_dir(fd, path)
        fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        check_dir(fd, path)
        yield fd
    finally:
        os.close(fd)


def utc(value):
    return datetime.fromtimestamp(value, timezone.utc).isoformat(timespec='seconds')


def read_state(fd, name=NAME):
    # Open nonblocking to avoid hangs on a substituted FIFO; validate the opened inode.
    file = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=fd)
    with os.fdopen(file, 'rb') as stream:
        info = os.fstat(stream.fileno())
        if (not stat.S_ISREG(info.st_mode) or stat.S_IMODE(info.st_mode) != 0o600
                or info.st_uid != os.geteuid() or info.st_nlink != 1 or info.st_size > 512):
            raise ValueError('Private diagnostics file invalid')
        raw = stream.read(513)
    match = STATE.fullmatch(raw.decode('ascii'))
    if not match:
        raise ValueError('Private diagnostics state invalid')
    token, issued, expires, label = match.groups()
    issued, expires = int(issued), int(expires)
    if expires-issued != TTL or label != utc(expires):
        raise ValueError('Private diagnostics timestamp invalid')
    return token, issued, expires


def replace(fd, path, now):
    token = secrets.token_hex(32)
    expires = now + TTL
    text = (f'Meshable read-only diagnostics\nURL: {ORIGIN}{PATH}?token={token}\n'
            f'Issued: {now}\nExpires: {expires}\nExpires UTC: {utc(expires)}\n')
    temp = '.access-' + secrets.token_hex(16) + '.private'
    file = os.open(temp, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=fd)
    try:
        with os.fdopen(file, 'wb') as stream:
            stream.write(text.encode('ascii'))
            stream.flush()
            os.fsync(stream.fileno())
        check_dir(fd, path)
        os.replace(temp, NAME, src_dir_fd=fd, dst_dir_fd=fd)
        os.fsync(fd)
        check_dir(fd, path)
        if read_state(fd) != (token, now, expires):
            raise ValueError('Private diagnostics readback failed')
    finally:
        try:
            os.unlink(temp, dir_fd=fd)
        except FileNotFoundError:
            pass


def provision(value, *, rotate=False, refresh_expired=False):
    path = private_path(value)
    # A simultaneous first visit may create the directory first. Never chmod or
    # repair an existing path; locked() validates its actual identity and mode.
    path.mkdir(mode=0o700, exist_ok=True)
    with locked(path) as fd:
        now = int(time.time())
        # Rotate, never copy a predecessor capability. Validate the old record
        # before removing it, and leave invalid/ambiguous state for owner review.
        try:
            read_state(fd, LEGACY_NAME)
        except FileNotFoundError:
            pass
        else:
            try:
                read_state(fd)
            except FileNotFoundError:
                pass
            replace(fd, path, now)
            os.unlink(LEGACY_NAME, dir_fd=fd)
            os.fsync(fd)
            return True
        try:
            _, issued, expires = read_state(fd)
        except FileNotFoundError:
            pass
        else:
            if not rotate:
                if refresh_expired and now >= expires:
                    pass
                elif refresh_expired and issued <= now < expires:
                    return False
                else:
                    raise ValueError('Existing state; explicitly rotate or review clock')
        replace(fd, path, now)
        return True


def redeem(value, supplied, *, require_review=False):
    path = private_path(value)
    with locked(path) as fd:
        if require_review and not reviewed_file(fd):
            raise PermissionError('Owner hosting review required')
        # Refuse partially migrated state, even if the new token exists.
        try:
            os.stat(LEGACY_NAME, dir_fd=fd, follow_symlinks=False)
        except FileNotFoundError:
            pass
        else:
            raise ValueError('Legacy diagnostic state requires migration')
        token, issued, expires = read_state(fd)
        now = int(time.time())
        if not (issued <= now < expires and hmac.compare_digest(token, supplied)):
            return False
        # Commit replacement before any report is generated or returned. Uncertain
        # writes fail closed; the owner can retrieve the next URL or review state.
        replace(fd, path, now)
        return True


def handle(env, report):
    def result(status, obj, extra=()):
        return status, 'application/json; charset=utf-8', json.dumps(obj, sort_keys=True).encode(), list(extra)
    # Only the canonical HTTPS origin. No forwarded-header trust or local HTTP
    # bypass. The response has no cookies, redirects, scripts, or subresources.
    if env.get('REQUEST_METHOD') != 'GET':
        return result('405 Method Not Allowed', {'error':'get_required'}, [('Allow','GET')])
    if not canonical(env):
        return result('403 Forbidden', {'error':'canonical_https_required'})
    if env.get('HTTP_SEC_PURPOSE') or env.get('HTTP_PURPOSE') or env.get('HTTP_X_MOZ'):
        return result('403 Forbidden', {'error':'prefetch_not_allowed'})
    value = os.environ.get('MESHABLE_DIAGNOSTICS_DIR')
    review = os.environ.get('MESHABLE_DIAGNOSTICS_QUERY_REVIEWED')
    require_review = False
    if value is not None:
        if not value or review != '1':
            return result('503 Service Unavailable', {'error':'diagnostics_not_enabled'})
    else:
        if os.environ.get('MESHABLE_DIAGNOSTICS_AUTO') == '0' or review not in (None, '1'):
            return result('503 Service Unavailable', {'error':'diagnostics_not_enabled'})
        try:
            value = str(automatic_path(env))
        except (OSError, ValueError, UnicodeError, OverflowError, KeyError, ImportError, RuntimeError, TypeError):
            return result('503 Service Unavailable', {'error':'diagnostics_unavailable'})
        require_review = review is None
    # Exact raw query grammar; no duplicate or encoded aliases, no token echo.
    query = env.get('QUERY_STRING','')
    if len(query) != 70 or not query.startswith('token=') or not TOKEN.fullmatch(query[6:]):
        return result('403 Forbidden', {'error':'invalid_or_expired_access'})
    try:
        if not redeem(value, query[6:], require_review=require_review):
            return result('403 Forbidden', {'error':'invalid_or_expired_access'})
    except PermissionError:
        return result('503 Service Unavailable', {'error':'diagnostics_not_enabled'})
    except (FileNotFoundError, ValueError, UnicodeError, OverflowError, OSError, RuntimeError):
        return result('503 Service Unavailable', {'error':'diagnostics_unavailable'})
    try:
        return result('200 OK', report())
    except Exception:
        # Deliberately do not log or return exception text, request or credentials.
        return result('503 Service Unavailable', {'error':'report_unavailable_token_consumed'})
