"""Run the disposable Android 34 emulator at a lower resolution, preserving its aspect ratio."""
import argparse
from pathlib import Path
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
QA = ROOT/'build/qa309'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--serial', required=True)
    parser.add_argument('--seconds', type=int, default=1800)
    parser.add_argument('--tag', default='balanced')
    parser.add_argument('--play', action='store_true',help='Use the profile interactively, without QA accounts')
    args = parser.parse_args()
    if not args.play and args.serial not in ('127.0.0.1:5585','emulator-5584'):
        parser.error('Use the dedicated QA emulator only')
    adb = [str(Path(os.environ['ANDROID_HOME'])/'platform-tools/adb.exe'),'-s',args.serial]
    def shell(*params):
        return subprocess.check_output(adb+['shell',*params],text=True,timeout=25).strip()
    if (shell('getprop','ro.kernel.qemu')!='1' or
            shell('wm','size')!='Physical size: 1080x2280' or
            shell('wm','density')!='Physical density: 440'):
        parser.error('Expected unmodified 1080x2280 emulator')
    if not args.play and (os.getenv('COMPOSE_PROJECT_NAME')!='m2qa269' or os.getenv('COMPOSE_FILE')!='compose.qa269.yaml'):
        parser.error('Temporary QA server required')
    try:
        shell('wm','size','720x1520')
        shell('wm','density','293')
        if 'Override size: 720x1520' not in shell('wm','size'):
            raise RuntimeError('Emulator did not apply the requested resolution')
        if args.play:
            shell('am','start','-n','dev.metin2local.portable/.GameActivity')
            print('Perfil activo. Pulsa Intro aquí para restaurar la resolución original.',flush=True)
            sys.stdin.readline()
            return 0
        return subprocess.call([sys.executable,str(ROOT/'herramientas/launch_memory_smoke.py'),
            '--serial', args.serial,'--version','267','--seconds',str(args.seconds),'--tag',args.tag],cwd=ROOT)
    finally:
        try:
            shell('wm','density','reset')
        finally:
            shell('wm','size','reset')
        print(shell('wm','size'),shell('wm','density'),flush=True)


if __name__=='__main__':
    raise SystemExit(main())
