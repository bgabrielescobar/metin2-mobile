"""Freeze evidence for shared combat phase A, independently of the map APK."""
from __future__ import annotations
import hashlib
import json
import shutil
import struct
from datetime import datetime, timezone
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def need(ok, message):
    if not ok:
        raise RuntimeError(message)


def elf(path, machine):
    data = path.read_bytes()
    need(data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == machine,
         'ELF/arquitectura incorrecta: ' + str(path))
    offset = struct.unpack_from('<Q', data, 32)[0]
    stride, count = struct.unpack_from('<HH', data, 54)
    loads = 0
    for index in range(count):
        row = offset + index * stride
        if struct.unpack_from('<I', data, row)[0] != 1:
            continue
        file_offset, address = struct.unpack_from('<QQ', data, row + 8)
        alignment = struct.unpack_from('<Q', data, row + 48)[0]
        need(alignment >= 16384 and file_offset % 16384 == address % 16384,
             'Segmento incompatible con páginas de 16 KiB: ' + str(path))
        loads += 1
    need(loads > 0, 'ELF sin segmentos LOAD.')
    return dict(path=path.relative_to(PROJECT).as_posix(), bytes=len(data), sha256=sha(path),
                machine=machine, load_segments=loads, loads_16k=True)


def main():
    read = lambda name: json.loads((PROJECT / 'build' / name).read_bytes())
    core, pc, native = (read(n) for n in ('resultado-core.json', 'resultado-pc.json', 'resultado-combate-nativo-android.json'))
    tests = PROJECT / 'build/logs/core-tests.log'
    need(core.get('success') and core.get('tests_passed') and
         '100% tests passed, 0 tests failed out of 31' in tests.read_text(encoding='utf-8'), 'Faltan los 31 contratos.')
    need('m2_combat_client_test' in tests.read_text(encoding='utf-8'), 'Falta el contrato de combate.')
    need(pc.get('success') and pc.get('pack_adapter_verified') and pc.get('deployed') is False, 'Falta compilar PC.')
    need(native.get('success') and native.get('scenarios') == 3 and native.get('abi') == 'arm64-v8a' and
         native.get('temporary_executable_removed') and native.get('uses_lan_server') is False and
         native.get('modifies_app') is False, 'Falta ejecutar/limpiar el contrato nativo Android.')
    names = ['compartido/include/m2/net/GameClient.h', 'compartido/src/GameClient.cpp', 'compartido/GameClient.cmake',
             'compartido/tests/game_client_test.cpp', 'compartido/tests/combat_client_test.cpp',
             'herramientas/combat_native_smoke.py', 'herramientas/verificar_combate_base.py']
    compiled_inputs = names[:5]
    binaries = {}
    for abi, machine in (('arm64-v8a', 183), ('x86_64', 62)):
        root = PROJECT / ('build/android-' + abi)
        paths = [root / 'plataformas/android/libm2portable.so', root / 'compartido/m2_combat_client_test']
        for path in paths:
            need(all(path.stat().st_mtime_ns >= (PROJECT / n).stat().st_mtime_ns for n in compiled_inputs),
                 'Binario anterior a los fuentes: ' + str(path))
        binaries[abi] = [elf(path, machine) for path in paths]
    need(binaries['arm64-v8a'][1]['sha256'] == native['executable_sha256'], 'El contrato nativo cambió después de la prueba.')
    delivery = PROJECT / 'entregas/parche-terreno-0.17.1'
    receipt = json.loads((delivery / 'entrega.json').read_bytes())
    for row in receipt['files']:
        need(sha(delivery / row['file']) == row['sha256'], 'Entrega de terreno modificada.')
    dest = PROJECT / 'verificacion'
    evidence = []
    for source, name in ((tests, 'core-tests'), (PROJECT/'build/logs/core-build.log', 'core-build'),
                         (PROJECT/'build/logs/pc-build.log', 'pc-build'),
                         (PROJECT/'build/resultado-combate-nativo-android.json', 'android-nativo')):
        target = dest / ('combate-base-18-' + name + '.txt')
        shutil.copyfile(source, target)
        evidence.append(dict(path=target.relative_to(PROJECT).as_posix(), sha256=sha(target)))
    report = dict(status='verified-shared-combat-foundation', created_utc=datetime.now(timezone.utc).isoformat(),
                  shared_contracts=31, pc_compiled=True, pc_deployed=False, android_binaries=binaries,
                  physical_native_contract=native, mobile_combat_ui=False, live_lan_combat_verified=False,
                  installed_apk_version='0.17.1', installed_apk_proof='verificacion/parche-terreno-0.17.1.json',
                  source_sha256={n: sha(PROJECT/n) for n in names}, evidence=evidence)
    path = dest / 'combate-base-18.json'
    path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(success=True, shared_contracts=31, android_native_scenarios=3,
                          physical_model=native['model'], proof=path.relative_to(PROJECT).as_posix())))


if __name__ == '__main__':
    main()
