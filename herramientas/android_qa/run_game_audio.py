"""Build a separate debug instrumentation APK and verify effects on a named disposable AVD."""
from pathlib import Path
import argparse
import os
import re
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE = Path(__file__).resolve().parent / 'audio'
PACKAGE = 'dev.metin2local.portable'
TEST = 'dev.metin2local.audioqa'


def run(*args):
    return subprocess.run(list(map(str, args)), check=True, capture_output=True,
                          text=True, timeout=120).stdout.strip()


def build(out, sdk):
    tools = sdk/'build-tools/34.0.0'
    jar = sdk/'platforms/android-34/android.jar'
    src = ROOT/'plataformas/android/java/dev/metin2local/portable'
    classes = out/'classes'
    classes.mkdir()
    run('javac','-encoding','UTF-8','--release','8','-classpath',jar,'-d',classes,
        src/'NearbyBalance.java',src/'GameAudio.java',SOURCE/'AudioProbe.java')
    bytecode = out/'probe.jar'
    with zipfile.ZipFile(bytecode,'w') as z:
        for f in classes.rglob('AudioProbe*.class'):
            z.write(f,f.relative_to(classes).as_posix())
    run('java','-Xmx256m','-XX:+UseSerialGC','-cp',sdk/'build-tools/36.1.0/lib/d8.jar',
        'com.android.tools.r8.D8','--lib',jar,'--min-api','26','--output',out,bytecode)
    unsigned = out/'raw.apk'
    run(tools/'aapt2.exe','link','-o',unsigned,'-I',jar,'--manifest',SOURCE/'AndroidManifest.xml')
    with zipfile.ZipFile(unsigned,'a') as z:
        z.write(out/'classes.dex','classes.dex')
    aligned = out/'aligned.apk'
    dest = out/'audioqa.apk'
    run(tools/'zipalign.exe','-f','4',unsigned,aligned)
    signer = ['java','-Xmx192m','-jar',tools/'lib/apksigner.jar']
    run(*signer,'sign','--ks',ROOT/'.local/android-debug.keystore','--ks-pass','pass:android',
        '--key-pass','pass:android','--ks-key-alias','androiddebugkey','--out',dest,aligned)
    run(*signer,'verify',dest)
    return dest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',type=Path,default=os.getenv('ANDROID_HOME'))
    parser.add_argument('--serial',required=True)
    parser.add_argument('--avd',required=True)
    args = parser.parse_args()
    if not args.sdk or not re.fullmatch('emulator-[0-9]+',args.serial):
        parser.error('Select an Android SDK and emulator serial.')
    adb = [args.sdk/'platform-tools/adb.exe','-s',args.serial]
    def owned():
        return (run(*adb,'emu','avd','name').splitlines()[0].strip()==args.avd
                and run(*adb,'shell','getprop','ro.kernel.qemu')=='1')
    if not owned() or 'package:'+TEST in run(*adb,'shell','pm','list','packages').splitlines():
        parser.error('AVD mismatch or test package already present.')
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as work:
        apk = build(Path(work),args.sdk)
        if not owned():
            raise RuntimeError('AVD changed')
        run(*adb,'install','-t',apk)
        try:
            result = run(*adb,'shell','am','instrument','-w',TEST+'/'+PACKAGE+'.AudioProbe')
            print(result)
            if 'test=PASS' not in result or 'INSTRUMENTATION_CODE: -1' not in result:
                raise RuntimeError('Effects test failed.')
        finally:
            if owned():
                run(*adb,'uninstall',TEST)


if __name__=='__main__':
    main()
