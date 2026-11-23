"""Android platform adapters for the original packaged UI scripts.

Only the platform/pack contracts below are supplied. The game login controller,
network modules, account authentication and gameplay are not emulated here.
"""
import sys
import io
import importlib.util
import importlib.machinery
import builtins
import pack
import _m2platform


class _Log:
    encoding = 'utf-8'
    def write(self, text):
        _m2platform.Trace(str(text))
        return len(text)
    def flush(self):
        pass


sys.stdout = _Log()
sys.stderr = _Log()


def _decode(data):
    # Same fallback order as the current desktop system.py pack-file adapter.
    if isinstance(data, str):
        return data
    for encoding in ('utf-8-sig', 'cp949', 'latin-1'):
        try:
            return data.decode(encoding)
        except UnicodeError:
            pass
    raise UnicodeError('Cannot decode packed text')


def pack_open(name, mode='rb'):
    if mode not in ('r', 'rb'):
        raise ValueError('Packed resources are read-only')
    data = pack.Get(name)
    if mode == 'rb':
        return io.BytesIO(data)
    return io.StringIO(_decode(data).replace('\r\n', '\n').replace('\r', '\n'))


builtins.pack_open = pack_open


class _PackLoader:
    def __init__(self, path):
        self.path = path
    def create_module(self, spec):
        return None
    def get_source(self, fullname):
        return _decode(pack.Get(self.path))
    def exec_module(self, module):
        module.__file__ = 'pack://' + self.path
        code = compile(self.get_source(module.__name__), module.__file__, 'exec')
        exec(code, module.__dict__)


class _ResourcesFinder:
    def find_spec(self, fullname, path=None, target=None):
        if '.' not in fullname:
            native = _m2platform.ExtensionPath(fullname)
            if native:
                loader = importlib.machinery.ExtensionFileLoader(fullname, native)
                return importlib.util.spec_from_loader(fullname, loader, origin=native)
        stem = fullname.replace('.', '/')
        for candidate, package in ((stem + '/__init__.py', True), (stem + '.py', False)):
            if pack.Exist(candidate):
                loader = _PackLoader(candidate)
                spec = importlib.util.spec_from_loader(fullname, loader, origin='pack://' + candidate,
                                                      is_package=package)
                if package:
                    spec.submodule_search_locations = ['pack://' + stem]
                return spec
        return None


# Built-ins/frozen modules and the bundled stdlib take priority over game files.
sys.meta_path.append(_ResourcesFinder())


def run_contracts():
    import json
    import struct
    import math
    import zlib
    import hashlib
    import socket
    import marshal
    assert struct.unpack('<I', struct.pack('<I', 0xDEADBEEF))[0] == 0xDEADBEEF
    assert json.loads(json.dumps({'n': [1, 2, 3]}))['n'][2] == 3
    assert math.isclose(math.sqrt(81), 9)
    assert zlib.decompress(zlib.compress(b'Metin2' * 80)) == b'Metin2' * 80
    assert hashlib.sha256(b'abc').hexdigest() == 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'
    connection = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    connection.close()  # No connection to a server is made by this contract.
    namespace = {}
    exec(marshal.loads(marshal.dumps(compile('result=sum(range(101))', '<contract>', 'exec'))), namespace)
    assert namespace['result'] == 5050
    assert pack.Exist('UIScript/LoginWindow.py') and pack.Exist('uiScriptLocale.py')
    assert not pack.Exist('missing-contract-resource.py')
    try:
        pack.Get('missing-contract-resource.py')
    except FileNotFoundError:
        pass
    else:
        raise AssertionError('Missing resource did not fail')
    try:
        pack_open('uiScriptLocale.py', 'w')
    except ValueError:
        pass
    else:
        raise AssertionError('Archive writing was allowed')
    try:
        compile('def broken(:', '<negative-contract>', 'exec')
    except SyntaxError:
        pass
    else:
        raise AssertionError('Invalid Python source did not fail')
    return ['struct', 'json', 'math', 'zlib', 'hashlib', 'socket-creation', 'marshal',
            'missing-resource', 'read-only-pack', 'syntax-error-recovery']


CONTRACTS = run_contracts()
import uiScriptLocale  # Real module from root.pck; reads real locale/es text.
_globals = {'__builtins__': builtins, '__name__': 'metin2_original_login_layout',
            'SCREEN_WIDTH': 1024, 'SCREEN_HEIGHT': 768}
exec(compile(_decode(pack.Get('UIScript/LoginWindow.py')), 'pack://UIScript/LoginWindow.py', 'exec'),
     _globals)
LOGIN_LAYOUT = _globals['window']
assert LOGIN_LAYOUT['name'] == 'LoginWindow'
assert uiScriptLocale.LOGIN_CONNECT == 'Conectar'
assert 'Contrase' in uiScriptLocale.LOGIN_PASSWORD
print('Original login layout executed:', uiScriptLocale.LOGIN_CONNECT, uiScriptLocale.LOGIN_PASSWORD)

_select_globals = {'__builtins__': builtins, '__name__': 'metin2_original_select_layout',
                   'SCREEN_WIDTH': 1024, 'SCREEN_HEIGHT': 768}
exec(compile(_decode(pack.Get('UIScript/selectcharacterwindow.py')),
             'pack://UIScript/selectcharacterwindow.py', 'exec'), _select_globals)
SELECT_LAYOUT = _select_globals['window']
assert SELECT_LAYOUT['name'] == 'SelectCharacterWindow'
print('Original character selection layout executed')
