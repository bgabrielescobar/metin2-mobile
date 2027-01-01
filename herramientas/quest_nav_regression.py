"""Verify the server's quest route solver against the deployed Shinsoo map data."""
import array
import ctypes
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from build import PROJECT, VS_CMAKE, executable


def export_collision_grid(source, library, target):
    decompress=ctypes.CDLL(str(library)).lzo1x_decompress_safe
    decompress.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,
                         ctypes.POINTER(ctypes.c_size_t),ctypes.c_void_p]
    decompress.restype=ctypes.c_int
    raw=source.read_bytes()
    columns,rows=struct.unpack_from('<ii',raw)
    if (columns,rows)!=(16,20):
        raise RuntimeError('Shinsoo requiere 16 × 20 bloques de colisión')
    block_size=128
    stride=columns*block_size
    grid=bytearray(stride*rows*block_size)
    offset=8
    for by in range(rows):
        for bx in range(columns):
            size=struct.unpack_from('<I',raw,offset)[0]
            offset+=4
            compressed=raw[offset:offset+size]
            offset+=size
            payload=ctypes.create_string_buffer(block_size*block_size*4)
            output_size=ctypes.c_size_t(len(payload))
            if len(compressed)!=size or decompress(compressed,size,payload,ctypes.byref(output_size),None)!=0 or output_size.value!=len(payload):
                raise RuntimeError('Bloque de colisión LZO inválido')
            flags=array.array('I')
            flags.frombytes(payload.raw)
            collision=bytes(bool(value&129) for value in flags)
            for row in range(block_size):
                pos=(by*block_size+row)*stride+bx*block_size
                grid[pos:pos+block_size]=collision[row*block_size:(row+1)*block_size]
    if offset!=len(raw):
        raise RuntimeError('Datos extra en el mapa de colisión')
    target.write_bytes(grid)
    return hashlib.sha256(raw).hexdigest()


def main():
    game=PROJECT.parent
    scratch=PROJECT/'build/quest-nav-regression'
    scratch.mkdir(parents=True,exist_ok=True)
    source=game/'server/share/locale/english/map/metin2_map_a1/server_attr'
    grid=scratch/'shinsoo.bin'
    digest=export_collision_grid(source,game/'pruebas/map-lzo.dll',grid)
    cmake=executable('cmake',None,VS_CMAKE/'CMake/bin/cmake.exe')
    subprocess.run([cmake,'-S',str(PROJECT/'herramientas/quest_nav_regression'),'-B',str(scratch),
                    '-G','Visual Studio 17 2022','-A','Win32'],check=True)
    subprocess.run([cmake,'--build',str(scratch),'--config','Release','--target','quest_nav_regression'],check=True)
    result=subprocess.run([str(scratch/'Release/quest_nav_regression.exe'),str(grid)],check=True,capture_output=True,text=True)
    print(result.stdout,end='')
    (scratch/'resultado.json').write_text(json.dumps(dict(success=True,map_sha256=digest,checks=result.stdout.splitlines()),indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    main()
