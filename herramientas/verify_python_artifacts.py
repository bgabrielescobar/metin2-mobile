"""Verify ABI, dependency closure, 16 KiB LOAD alignment and APK library bytes."""
import argparse
import hashlib
import json
import re
import subprocess
import zipfile
from build import PROJECT,sdk_directory,ndk_directory
from python_bundle import python_root,native_files


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk');parser.add_argument('--python-root')
    args=parser.parse_args()
    ndk=ndk_directory(sdk_directory(args.sdk),None)
    readelf=ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-readelf.exe'
    root=python_root(PROJECT,args.python_root)
    build=json.loads((PROJECT/'build/resultado-android.json').read_text(encoding='utf-8'))
    system={'libc.so','libm.so','libdl.so','liblog.so','libandroid.so','libEGL.so','libGLESv3.so','libz.so'}
    result={}
    with zipfile.ZipFile(PROJECT/'entregas/Metin2-Base-Android.apk') as apk:
        for abi in build['abis_compiled']:
            files=[(PROJECT/('build/android-'+abi+'/plataformas/android/libm2portable.so'),'libm2portable.so')]+list(native_files(root,abi))
            names={name for _,name in files};records=[]
            for source,name in files:
                output=subprocess.check_output([str(readelf),'-h','-l','-d',str(source)],text=True)
                expected='AArch64' if abi=='arm64-v8a' else 'X86-64'
                machine=re.search(r'Machine:\s*(.+)',output)
                if not machine or expected not in machine.group(1):raise RuntimeError('ABI incorrecto: '+name)
                loads=[line.split() for line in output.splitlines() if line.lstrip().startswith('LOAD ')]
                if not loads or any(int(parts[-1],0)<16384 or (int(parts[2],0)-int(parts[1],0))%16384 for parts in loads):
                    raise RuntimeError('Falta alineacion de 16 KiB: '+name)
                needed=re.findall(r'Shared library: \[([^\]]+)\]',output)
                missing=set(needed)-names-system
                if missing:raise RuntimeError('Dependencia ausente de '+name+': '+str(sorted(missing)))
                digest=hashlib.sha256(source.read_bytes()).hexdigest()
                if hashlib.sha256(apk.read('lib/'+abi+'/'+name)).hexdigest()!=digest:
                    raise RuntimeError('El APK no contiene la biblioteca compilada: '+name)
                records.append(dict(name=name,sha256=digest,load_alignments=[int(parts[-1],0) for parts in loads],needed=needed))
            result[abi]=records
    report=dict(success=True,libraries=result,all_loads_16k=True,dependency_closure=True,apk_bytes_match=True)
    (PROJECT/'build/resultado-python-artefactos.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print('PASS ELF/APK: '+', '.join(abi+' '+str(len(records))+' bibliotecas' for abi,records in result.items()))


if __name__=='__main__':main()
