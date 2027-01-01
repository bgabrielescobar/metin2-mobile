"""Compile and run the offscreen GLES 3 object test on a named Android emulator."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--serial', required=True)
    parser.add_argument('--avd', required=True)
    parser.add_argument('--sdk', type=Path, default=os.getenv('ANDROID_HOME'))
    parser.add_argument('--ndk', default='27.3.13750724')
    args = parser.parse_args()
    if not args.sdk or not re.fullmatch('emulator-[0-9]+', args.serial):
        parser.error('Select the Android SDK and an emulator serial.')
    adb = [args.sdk/'platform-tools/adb.exe', '-s', args.serial]

    def read(*params):
        return subprocess.check_output([*adb, *params], text=True, timeout=15).strip().splitlines()[0].strip()

    if (read('emu','avd','name') != args.avd or
            read('shell','getprop','ro.kernel.qemu') != '1' or
            read('shell','getprop','ro.product.cpu.abi') != 'x86_64'):
        parser.error('Expected the named x86-64 emulator.')
    compiler = args.sdk/'ndk'/args.ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe'
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as temp:
        binary = Path(temp)/'check_objects'
        subprocess.run([compiler, '-std=c++17', '--target=x86_64-linux-android26', '-static-libstdc++',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                        '-Icompartido/include','-Iplataformas/android',
                        '-Lbuild/android-x86_64/compartido',
                        'herramientas/android_qa/object_instance_test.cpp','plataformas/android/ObjectView.cpp',
                        '-lm2_object_occlusion','-lm2_actor_picking','-lm2_terrain_shadow',
                        '-lm2_fog_environment','-lm2_world_objects','-lGLESv3','-lEGL','-llog',
                        '-o',binary],cwd=ROOT,check=True,timeout=120)
        remote = read('shell','mktemp','/data/local/tmp/m2-objects-XXXXXX')
        if not re.fullmatch('/data/local/tmp/m2-objects-[A-Za-z0-9]{6}', remote):
            raise ValueError('Unexpected path from Android mktemp')
        try:
            subprocess.run([*adb,'push',binary,remote], check=True,timeout=30)
            subprocess.run([*adb,'shell','chmod','700',remote], check=True,timeout=15)
            subprocess.run([*adb,'shell',remote], check=True,timeout=45)
        finally:
            if read('emu','avd','name') == args.avd:
                subprocess.run([*adb,'shell','rm',remote],check=True,timeout=15)


if __name__ == '__main__':
    main()
