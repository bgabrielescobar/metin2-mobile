"""Run the shared encrypted combat peer contract on one authorized Android.

Uses loopback and in-memory fixtures only, never the LAN server or app data.
Copies one hash-named executable to /data/local/tmp and removes that exact file.
The installed APK is deliberately left unchanged.
"""
from __future__ import annotations
import hashlib
import json
from datetime import datetime, timezone
from pathlib import Path
import subprocess
from build import PROJECT, sdk_directory


def main():
    adb = sdk_directory(None) / 'platform-tools/adb.exe'
    def command(*args, timeout=15):
        return subprocess.run([str(adb), *args], check=True, capture_output=True,
                              text=True, encoding='utf-8', timeout=timeout).stdout.strip()
    devices = [line.split()[0] for line in command('devices').splitlines()[1:]
               if len(line.split()) == 2 and line.split()[1] == 'device']
    if len(devices) != 1:
        raise RuntimeError('Se requiere exactamente un Android autorizado por ADB.')
    prefix = ('-s', devices[0])
    def device(*args, timeout=15):
        return command(*prefix, *args, timeout=timeout)
    abi = device('shell', 'getprop', 'ro.product.cpu.abi')
    if abi not in ('arm64-v8a', 'x86_64'):
        raise RuntimeError('ABI no compatible: ' + abi)
    binary = PROJECT / ('build/android-' + abi) / 'compartido/m2_combat_client_test'
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    remote = '/data/local/tmp/m2-combat-' + digest[:16]
    report = dict(success=False, started_utc=datetime.now(timezone.utc).isoformat(),
                  abi=abi, model=device('shell', 'getprop', 'ro.product.model'),
                  api=device('shell', 'getprop', 'ro.build.version.sdk'),
                  executable_sha256=digest, uses_lan_server=False, modifies_app=False)
    try:
        device('push', str(binary), remote)
        device('shell', 'chmod', '700', remote)
        result = device('shell', remote, timeout=45)
        expected = 'PASS shared combat: encrypted basic attack, range/cadence/modal guards, real damage/HP, own lifecycle, malformed frames and reset'
        if result != expected:
            raise RuntimeError('Resultado nativo inesperado: ' + result)
        if hashlib.sha256(binary.read_bytes()).hexdigest() != digest:
            raise RuntimeError('El ejecutable cambió durante la prueba.')
        report.update(success=True, scenarios=3, output=result)
    finally:
        device('shell', 'rm', '-f', remote)
        report['temporary_executable_removed'] = device('shell', 'test', '!', '-e', remote) == ''
        report['completed_utc'] = datetime.now(timezone.utc).isoformat()
        path = PROJECT / 'build/resultado-combate-nativo-android.json'
        path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(report, ensure_ascii=False))


if __name__ == '__main__':
    main()
