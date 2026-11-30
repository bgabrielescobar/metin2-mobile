"""Run the standalone CPU skinning benchmark on a connected Android device."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parent.parent
SUPPORTED_ABIS = ("arm64-v8a", "x86_64")


def default_adb():
    on_path = shutil.which("adb")
    if on_path:
        return on_path
    sdk = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    if sdk:
        return str(Path(sdk) / "platform-tools" / ("adb.exe" if os.name == "nt" else "adb"))
    if os.name == "nt":
        return str(Path.home() / "AppData/Local/Android/Sdk/platform-tools/adb.exe")
    return "adb"


def benchmark(adb, serial):
    prefix = [adb] + (["-s", serial] if serial else [])

    def command(*args, **options):
        return subprocess.run([*prefix, *map(str, args)], **options)

    def read(*args):
        result = command(*args, check=True, capture_output=True, encoding="utf-8", errors="replace")
        return result.stdout.strip()

    device_abis = read("shell", "getprop", "ro.product.cpu.abilist").split(",")
    abi = next((value for value in device_abis if value in SUPPORTED_ABIS), None)
    if abi is None:
        raise ValueError("El equipo no anuncia una arquitectura compatible: " + ",".join(device_abis))
    executable = ROOT / "build" / f"android-{abi}" / "compartido" / "m2_skinning_benchmark"
    if not executable.is_file():
        raise ValueError(f"Compila el objetivo m2_skinning_benchmark en build/android-{abi}.")

    device = read("shell", "getprop", "ro.product.model")
    api = read("shell", "getprop", "ro.build.version.sdk")
    directory = read("shell", "mktemp", "-d", "/data/local/tmp/m2-skinning.XXXXXX")
    if not re.fullmatch(r"/data/local/tmp/m2-skinning\.[A-Za-z0-9]{6}", directory):
        raise ValueError("ADB devolvió una ruta temporal inesperada.")

    remote = directory + "/benchmark"
    try:
        print(f"Equipo {device} · API {api} · {abi}", flush=True)
        command("push", executable, remote, check=True)
        command("shell", "chmod", "700", remote, check=True)
        command("shell", remote, check=True)
    finally:
        removed = command("shell", "rm", "-f", remote).returncode
        cleared = command("shell", "rmdir", directory).returncode
        if removed or cleared:
            print(f"No se pudo limpiar la ruta temporal {directory}.", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adb", default=default_adb(), help="Path to adb")
    parser.add_argument("--serial", help="Device serial when more than one device is attached")
    args = parser.parse_args()
    try:
        benchmark(args.adb, args.serial)
    except subprocess.CalledProcessError as error:
        if error.stderr:
            print(error.stderr.strip(), file=sys.stderr)
        parser.exit(1, f"ADB no completó la prueba (código {error.returncode}).\n")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
