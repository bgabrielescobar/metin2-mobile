"""Comprobación local de la APK de LAN. No abre conexiones ni modifica archivos."""
import argparse
from ipaddress import IPv4Address, IPv4Network
import json
from pathlib import Path
import re
import socket
import zipfile


PRIVATE = tuple(map(IPv4Network, ('10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16')))


def lan_ip(value):
    if not isinstance(value, str) or not any(IPv4Address(value) in net for net in PRIVATE):
        raise ValueError('Se necesita la versión LAN para una red privada.')
    return value


def apk_config(path):
    with zipfile.ZipFile(path) as package:
        entries = [e for e in package.infolist() if e.filename == 'assets/connection.json']
        if len(entries) != 1 or not 0 < entries[0].file_size < 4096:
            raise ValueError('La APK necesita una configuración de conexión única y válida.')
        config = json.loads(package.read(entries[0]))
    if not isinstance(config, dict) or config.get('auth_port') != 11000 or config.get('game_port', 11011) != 11011:
        raise ValueError('La APK usa otros puertos de acceso o juego.')
    return lan_ip(config.get('host'))


def assigned(ip):
    try:
        with socket.socket() as check:
            check.bind((ip, 0))
        return True
    except OSError:
        return False


def diagnose(root, apk):
    host = apk_config(apk)
    network = json.loads((root/'network.json').read_bytes())
    if not isinstance(network, dict) or network.get('mode') != 'lan':
        raise ValueError('El servidor no está en modo LAN.')
    text = (root/'server/share/conf/game.txt').read_text(encoding='utf-8-sig')
    pc = (root/'client/assets/root/serverinfo.py').read_text(encoding='utf-8-sig')
    addresses = {
        'Red del servidor': [network.get('host')],
        'Servidor de juego': re.findall(r'(?m)^BIND_IP:[ \t]*(\S+)', text),
        'Cliente PC sin empaquetar': re.findall(r'''(?m)^SERVER_IP\s*=\s*["']([^"']+)["']''', pc),
    }
    errors = []
    if not assigned(host):
        errors.append('La dirección de la APK ya no pertenece a este PC. Revisa la IP antes de generar la APK.')
    for name, values in addresses.items():
        if len(values) != 1:
            raise ValueError(f'{name} debe tener una sola IP.')
        if lan_ip(values[0]) != host:
            errors.append(f'{name} usa {values[0]} y la APK usa {host}.')
    return host, errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('apk', type=Path)
    args = parser.parse_args()
    try:
        host, errors = diagnose(Path(__file__).resolve().parents[2], args.apk)
    except (ValueError, OSError, zipfile.BadZipFile, RuntimeError) as err:
        print('No se pudo comprobar la configuración LAN.', err)
        return 2
    print('IP de la APK', host)
    if errors:
        print(*errors, sep='\n')
        print('Revisa la configuración LAN del proyecto antes de jugar. No se cambió ningún ajuste.')
        return 1
    print('Las direcciones coinciden. Falta comprobar el acceso desde el teléfono.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
