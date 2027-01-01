"""Alinea la LAN del juego detenido con la APK local sin iniciar servicios."""
import argparse
from contextlib import ExitStack
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import tempfile

from lan_android import apk_config, assigned, diagnose, lan_ip

NETWORK = 'network.json'
GAME = 'server/share/conf/game.txt'
PC = 'client/assets/root/serverinfo.py'
PACK = 'client/pack/root.pck'
NOTE = 'ACCESO-LOCAL.txt'
FILES = (NETWORK, GAME, PC, PACK)
PORTS = (9000, 11000, 11011, 11012, 11013, 11021, 11022, 11023, 11991)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_digest(path):
    sha = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            sha.update(block)
    return sha.hexdigest()


def replace_line(data, pattern, old, new):
    rows = list(re.finditer(pattern, data, re.MULTILINE))
    if len(rows) != 1 or rows[0][1] != old.encode():
        raise ValueError('Dirección ambigua o distinta a la prevista.')
    begin, end = rows[0].span(1)
    return data[:begin] + new.encode() + data[end:]


def updated(before, old, new):
    if lan_ip(old) == lan_ip(new):
        raise ValueError('La IP ya está configurada.')
    net = json.loads(before[NETWORK])
    if net != {'mode': 'lan', 'host': old}:
        raise ValueError('Se esperaba el perfil LAN de origen.')
    changes = {
        NETWORK: replace_line(before[NETWORK], rb'"host"\s*:\s*"([^"]+)"', old, new),
        GAME: replace_line(before[GAME], rb'^BIND_IP:[ \t]*(\S+)[ \t]*\r?$', old, new),
        PC: replace_line(before[PC], rb'''^SERVER_IP[ \t]*=[ \t]*["']([^"']+)["'][ \t]*\r?$''', old, new)
    }
    if NOTE in before:
        changes[NOTE] = replace_line(before[NOTE], rb'^Servidor:[ \t]*(\S+)[ \t]*\r?$', old, new)
    return changes


def verify_pack(probe, pack, pc):
    report = json.loads(subprocess.check_output([str(probe), str(pack), 'serverinfo.py'], timeout=20))
    if not report['ok'] or report['resource_sha256'] != digest(pc):
        raise ValueError('El paquete del cliente y su archivo de red no coinciden.')


def build_pack(root, pc, base, probe=None):
    # Use the existing client tool with a staged root and an empty output directory.
    with tempfile.TemporaryDirectory(dir=base) as folder:
        staging = Path(folder)
        assets = staging/'assets'
        pack = staging/'pack'
        pack.mkdir()
        shutil.copytree(root/'client/assets/root', assets/'root', symlinks=True)
        if any(p.is_symlink() for p in assets.rglob('*')):
            raise ValueError('No se admiten enlaces en la copia del cliente.')
        (assets/'root/serverinfo.py').write_bytes(pc)
        subprocess.run([str(root/'client/assets/PackMaker.exe'), '--input', 'root', '--output', '../pack'],
                       cwd=assets, check=True, timeout=100, stdout=subprocess.DEVNULL)
        if probe:
            verify_pack(probe, pack/'root.pck', pc)
        result = (pack/'root.pck').read_bytes()
        if not result:
            raise ValueError('Paquete de PC vacío.')
        return result


def stopped(root):
    if json.loads((root/'runtime-pids.json').read_bytes()) != []:
        raise ValueError('Cierra el servidor antes de sincronizar.')
    with ExitStack() as stack:
        for port in PORTS:
            sock = stack.enter_context(socket.socket())
            if hasattr(socket, 'SO_EXCLUSIVEADDRUSE'):
                sock.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            sock.bind(('0.0.0.0', port))


def write_in_place(path, data):
    # Keep file attributes and local ACLs.
    with path.open('r+b') as dest:
        dest.write(data)
        dest.truncate()
        dest.flush()
        os.fsync(dest.fileno())


def commit(root, before, after, verify):
    if set(before) != set(after):
        raise ValueError('Plan incompleto.')
    touched = []
    try:
        for name, content in after.items():
            file = root/name
            if file.read_bytes() != before[name]:
                raise ValueError('Cambio concurrente en ' + name)
            touched.append(name)
            write_in_place(file, content)
        if any((root/name).read_bytes() != data for name, data in after.items()):
            raise ValueError('Falló la verificación de los archivos.')
        verify()
    except BaseException:
        for name in reversed(touched):
            write_in_place(root/name, before[name])
        raise


def sync(root, apk, old, target, backup, apply=False, probe=None):
    if apk_config(apk) != lan_ip(target) or not assigned(target):
        raise ValueError('La APK y la IP asignada al equipo deben coincidir.')
    if file_digest(apk) != apk.with_suffix('.apk.sha256').read_text().split()[0].lower():
        raise ValueError('No coincide la suma de la APK.')
    stopped(root)
    before = {name:(root/name).read_bytes() for name in FILES}
    if (root/NOTE).exists():
        before[NOTE] = (root/NOTE).read_bytes()
    after = updated(before, old, target)
    if probe:
        verify_pack(probe, root/PACK, before[PC])
    after[PACK] = build_pack(root, after[PC], backup.parent, probe)
    if after[PACK] == before[PACK] or not 0.9 < len(after[PACK])/len(before[PACK]) < 1.1:
        raise ValueError('Revisa el paquete de PC antes de continuar.')
    if not apply:
        print('Simulación correcta. No se modificó el servidor.')
        return
    stopped(root)
    if not assigned(target):
        raise ValueError('La dirección cambió durante la preparación.')
    backup.mkdir()
    # Never duplicate the login note. Save only its reversible server line.
    for name in FILES:
        dest = backup/name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(before[name])
        if dest.read_bytes() != before[name]:
            raise ValueError('Copia de seguridad incompleta.')
    report = dict(old=old, target=target, server_note=NOTE in before,
                  original={k:digest(before[k]) for k in FILES},
                  installed={k:digest(after[k]) for k in FILES})
    (backup/'plan.json').write_text(json.dumps(report, indent=2), encoding='utf8')
    def verify():
        if probe:
            verify_pack(probe, root/PACK, after[PC])
        if diagnose(root, apk) != (target, []):
            raise ValueError('La verificación de LAN no coincide.')
    commit(root, before, after, verify)
    print('LAN sincronizada.', target, 'Copia en', backup)


def restore(root, backup, old, target, apply=False):
    plan = json.loads((backup/'plan.json').read_bytes())
    if plan['old'] != lan_ip(old) or plan['target'] != lan_ip(target):
        raise ValueError('La copia corresponde a otra red.')
    stopped(root)
    current = {k:(root/k).read_bytes() for k in FILES}
    original = {k:(backup/k).read_bytes() for k in FILES}
    for k in FILES:
        if digest(current[k]) != plan['installed'][k] or digest(original[k]) != plan['original'][k]:
            raise ValueError('Restauración cancelada por un cambio posterior en ' + k)
    if plan['server_note']:
        current[NOTE] = (root/NOTE).read_bytes()
        original[NOTE] = replace_line(current[NOTE], rb'^Servidor:[ \t]*(\S+)[ \t]*\r?$', target, old)
    expected = updated(original, old, target)
    if any(current[k] != data for k, data in expected.items()):
        raise ValueError('La copia modificaría otros ajustes.')
    if not apply:
        print('Copia verificada. Simulación sin cambios.')
        return
    stopped(root)
    commit(root, current, original, lambda: None)
    print('Restaurada la dirección anterior.', old)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('apk', type=Path)
    parser.add_argument('--lector', type=Path)
    parser.add_argument('--origen', required=True)
    parser.add_argument('--destino', required=True)
    parser.add_argument('--aplicar', action='store_true')
    parser.add_argument('--restaurar', action='store_true')
    args = parser.parse_args()
    project = Path(__file__).resolve().parents[1]
    name = 'lan-' + lan_ip(args.origen) + '-a-' + lan_ip(args.destino)
    if args.restaurar:
        restore(project.parent, project/'.local'/name, args.origen, args.destino, args.aplicar)
    else:
        sync(project.parent, args.apk, args.origen, args.destino, project/'.local'/name, args.aplicar, args.lector)


if __name__ == '__main__':
    main()
