"""Inventario y paquetes locales del árbol de trabajo, sin bases ni credenciales.

No usa ``git archive``: incluye fuentes nuevos aunque aún no estén versionados.
No cambia, genera ni compila el juego. Las bibliotecas .lib son dependencias
locales de Windows; incluirlas no declara derechos de distribución pública.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import sys
import zipfile
import uuid

FORMAT = "metin2-working-tree-v1"
PACKAGES = ("fuentes", "contenido")
MANIFEST_NAME = "MANIFEST.sha256.json"
PROJECT = "proyecto-multiplataforma"
CHUNK_SIZE = 1024 * 1024
REPARSE_POINT = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0x400)

SOURCE_DIRS = {
    "client-src": ("src", "buildtool", "extern", "vendor"),
    "server-src": ("src", "include", "buildtool", "vendor"),
}
SOURCE_TOP = {"cmakelists.txt", "readme.md", ".gitattributes", ".gitignore", "license", "license.txt", "copying", "notice"}
ROOT_CONFIGS = {
    "bonos-equipo.json", "companeros.json", "enemigos.json", "guerras.json",
    "herencia.json", "inventario.json", "patrullas.json", "progresion.json",
    "traducciones-misiones-claves.json", "traducciones-misiones-extra.json",
    "traducciones-opciones-misiones.json",
}
ROOT_TOOLS = {
    "actualizar-recursos-companeros.py", "construir-contenido-economia.py",
    "setup-local.py", "prepare-client.py", "exportar-cliente.py", "manage-local.py",
    "cuentas.py", "copia-seguridad.py", "registro-servidor.py", "registro.html",
    "registro.js", "compose.yaml", "leeme.md", "diseno-sistema-mascotas.md",
    "migrar-guerras.py", "migrar-herencia.py", "migrar-inventario-270.py",
    "migrar-inventario.py", "migrar-pendientes-tres-ranuras.py",
    "migrar-piedras-pendientes.py", "migrar-progresion.py",
}
CONFIGURATORS = {
    "baules-aprendiz", "bonos-equipo", "companeros", "economia", "enemigos",
    "guerras", "herencia", "inventario", "lan", "navegacion", "patrullas",
    "piedras-pendientes", "progresion", "servicios-ciudades",
}
ROOT_TOOLS.update("configurar-%s.py" % name for name in CONFIGURATORS)
DENIED_DIRS = {
    ".git", ".hg", ".svn", "__pycache__", ".pytest_cache", "node_modules",
    "logs", "log", "backups", "trabajo", "python-android", "modelos-android", "sdk", "ndk",
    "entregas", "respaldo-inicial", "respaldo-hito-02", ".local", "zz_ignore_old", "obj", "objs",
    "debug", "release", "relwithdebinfo", ".idea", ".vs",
}
DENIED_NAMES = {
    "local-test-login.json", "runtime-pids.json", "cmakecache.txt",
    "cmake_install.cmake", "compile_commands.json", "build.ninja", ".ninja_log",
    ".ninja_deps", "cmakecheckcache", "install_manifest.txt",
}
DENIED_SUFFIXES = {
    ".exe", ".dll", ".pdb", ".obj", ".o", ".a", ".so", ".exp", ".idb",
    ".ilk", ".tlog", ".pyc", ".pyo", ".log", ".sql", ".dump", ".sqlite",
    ".sqlite3", ".db", ".pem", ".key", ".pfx", ".p12", ".jks", ".keystore",
}


class SnapshotError(Exception):
    """El paquete no puede capturarse/verificarse de forma consistente."""


def safe_relative(value: str) -> PurePosixPath:
    if not isinstance(value, str) or not value or "\\" in value or ":" in value or "\x00" in value:
        raise SnapshotError("Ruta de manifiesto inválida.")
    parts = value.split("/")
    if any(part in ("", ".", "..") for part in parts):
        raise SnapshotError("No se admiten rutas absolutas ni segmentos de recorrido.")
    relative = PurePosixPath(value)
    if relative.is_absolute():
        raise SnapshotError("No se admiten rutas absolutas.")
    return relative


def _vendor_build_source(parts: tuple[str, ...], index: int) -> bool:
    """zstd/build/cmake y FreeType/builds son FUENTES necesarias, no builds."""
    if len(parts) < 4 or parts[1] != "vendor" or index != 3:
        return False
    if parts[2].startswith("zstd-") and parts[index] == "build":
        return len(parts) == 4 or parts[4] == "cmake"
    return parts[2].startswith("freetype-") and parts[index] == "builds"


def _world_texture_directory(parts: tuple[str, ...], index: int) -> bool:
    """Original Zone asset names, not compiler output directories."""
    return (index == 6 and parts[:5] == (PROJECT, "dependencias", "objetos-mundo", "ymir work", "zone")
            and parts[5] in ("a", "b", "c") and parts[index] in ("building", "obj"))


def excluded(relative: PurePosixPath) -> bool:
    parts = tuple(part.casefold() for part in relative.parts)
    for index, name in enumerate(parts):
        if (name in DENIED_DIRS or name == "cmakefiles") and not _world_texture_directory(parts, index):
            return True
        if name.startswith("build") and name != "buildtool" and "." not in name and not _vendor_build_source(parts, index) and not _world_texture_directory(parts, index):
            return True
    name = parts[-1]
    if name == ".env" or name.startswith(".env.") or name.startswith("acceso-") or name in DENIED_NAMES:
        return True
    if name.startswith(("qa-", "qa_")) or name.endswith(("qa-enable.json", "qa-control.json")):
        return True
    if PurePosixPath(name).suffix in DENIED_SUFFIXES:
        return True
    if name.endswith(".lib") and parts[:3] != ("client-src", "extern", "library"):
        return True
    return parts in (("server", "share", "conf", "game.txt"), ("server", "share", "conf", "db.txt"))


def package_for(relative: PurePosixPath) -> str | None:
    if excluded(relative):
        return None
    p = tuple(part.casefold() for part in relative.parts)
    if p[0] in SOURCE_DIRS:
        if (len(p) == 2 and p[1] in SOURCE_TOP) or (len(p) > 2 and p[1] in SOURCE_DIRS[p[0]]):
            return "fuentes"
    if p[0] == PROJECT and len(p) > 1:
        return "fuentes"
    if p[0] == "port-android" and (p[1:2] == ("compat",) or p[1:3] in (("prototipo", "src"), ("prototipo", "host-test"))):
        return "fuentes"
    if len(p) == 1 and (p[0] in ROOT_CONFIGS or p[0] in ROOT_TOOLS or re.fullmatch(r"guia-[a-z0-9-]+\.md", p[0])):
        return "fuentes"
    if p == ("database-init", "01-import.sh"):
        return "fuentes"
    if len(p) > 2 and p[:2] in (("client", "assets"), ("client", "bgm")):
        return "contenido"
    if p in (("client", "pack", "root.pck"), ("client", "pack", "locale.pck")):
        return "contenido"
    if len(p) > 3 and p[:3] == ("server", "share", "locale"):
        return "contenido"
    if len(p) == 4 and p[:3] == ("server", "share", "conf"):
        if p[3] in ("item_proto.txt", "mob_proto.txt") or re.fullmatch(r"(?:item|mob)_names(?:_[a-z]{2})?\.txt", p[3]):
            return "contenido"
    return None


def _stat_without_link(path: Path, relative: str):
    try:
        result = path.lstat()
    except OSError as error:
        raise SnapshotError("No se pudo leer: %s" % relative) from error
    if stat.S_ISLNK(result.st_mode) or getattr(result, "st_file_attributes", 0) & REPARSE_POINT:
        raise SnapshotError("Enlace/junction/reparse point dentro de la selección: %s" % relative)
    return result


def _checked_file(root: Path, relative: PurePosixPath) -> Path:
    path = root
    _stat_without_link(path, ".")
    for index, component in enumerate(relative.parts):
        path = path / component
        info = _stat_without_link(path, "/".join(relative.parts[:index + 1]))
        if index < len(relative.parts) - 1 and not stat.S_ISDIR(info.st_mode):
            raise SnapshotError("El padre no es un directorio: %s" % relative)
    if not stat.S_ISREG(info.st_mode):
        raise SnapshotError("No es un archivo regular: %s" % relative)
    return path


def _identity(info) -> tuple[int, ...]:
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns


def _stream_file(root: Path, relative: PurePosixPath, sink=None) -> tuple[int, str]:
    path = _checked_file(root, relative)
    before = _stat_without_link(path, str(relative))
    digest = hashlib.sha256()
    size = 0
    try:
        with path.open("rb") as source:
            opened = os.fstat(source.fileno())
            if _identity(opened) != _identity(before):
                raise SnapshotError("El archivo cambió al abrirlo: %s" % relative)
            while True:
                chunk = source.read(CHUNK_SIZE)
                if not chunk:
                    break
                digest.update(chunk)
                size += len(chunk)
                if sink is not None:
                    sink.write(chunk)
            after_handle = os.fstat(source.fileno())
    except OSError as error:
        raise SnapshotError("No se pudo capturar: %s" % relative) from error
    _checked_file(root, relative)
    after = _stat_without_link(path, str(relative))
    if size != before.st_size or _identity(before) != _identity(after_handle) or _identity(before) != _identity(after):
        raise SnapshotError("Archivo modificado durante la captura: %s" % relative)
    return size, digest.hexdigest()


def collect_paths(root: Path, packages=PACKAGES) -> dict[str, list[PurePosixPath]]:
    root = Path(root).absolute()
    if not stat.S_ISDIR(_stat_without_link(root, ".").st_mode):
        raise SnapshotError("La raíz debe ser un directorio.")
    selected = set(packages)
    if not selected or not selected <= set(PACKAGES):
        raise SnapshotError("Paquetes inválidos.")
    result = {package: [] for package in PACKAGES if package in selected}
    seen = set()

    def walk(path: Path, relative: PurePosixPath):
        if excluded(relative):
            return
        info = _stat_without_link(path, str(relative))
        if stat.S_ISDIR(info.st_mode):
            with os.scandir(path) as entries:
                children = sorted(entries, key=lambda entry: entry.name.casefold())
            for entry in children:
                walk(path / entry.name, relative / entry.name)
        elif stat.S_ISREG(info.st_mode):
            package = package_for(relative)
            if package in selected:
                key = str(relative).casefold()
                if key in seen:
                    raise SnapshotError("Colisión de nombres entre plataformas: %s" % relative)
                seen.add(key)
                result[package].append(relative)
        else:
            raise SnapshotError("Tipo de archivo no admitido: %s" % relative)

    for repo, directories in SOURCE_DIRS.items():
        repo_path = root / repo
        if not repo_path.exists():
            continue
        _stat_without_link(repo_path, repo)
        if "fuentes" in selected:
            for directory in directories:
                path = repo_path / directory
                if path.exists() or path.is_symlink():
                    walk(path, PurePosixPath(repo, directory))
            for path in sorted(repo_path.iterdir(), key=lambda item: item.name.casefold()):
                if path.name.casefold() in SOURCE_TOP:
                    walk(path, PurePosixPath(repo, path.name))
    if "fuentes" in selected:
        for directory in ("port-android/compat", "port-android/prototipo/src", "port-android/prototipo/host-test"):
            path = root / directory
            if path.exists() or path.is_symlink():
                current = root
                for part in PurePosixPath(directory).parts:
                    current /= part
                    _stat_without_link(current, str(current.relative_to(root)))
                walk(path, PurePosixPath(directory))
        project = root / PROJECT
        if project.exists() or project.is_symlink():
            walk(project, PurePosixPath(PROJECT))
        for path in sorted(root.iterdir(), key=lambda item: item.name.casefold()):
            relative = PurePosixPath(path.name)
            if package_for(relative) == "fuentes":
                walk(path, relative)
        path = root / "database-init" / "01-import.sh"
        if path.exists() or path.is_symlink():
            _stat_without_link(path.parent, "database-init")
            walk(path, PurePosixPath("database-init/01-import.sh"))
    if "contenido" in selected:
        for relative in ("client/assets", "client/bgm", "client/pack/root.pck", "client/pack/locale.pck", "server/share/locale"):
            path = root / relative
            # Parent components also cannot be junctions, even if the selected leaf is regular.
            if path.exists() or path.is_symlink():
                current = root
                for part in PurePosixPath(relative).parts:
                    current /= part
                    _stat_without_link(current, str(current.relative_to(root)))
                walk(path, PurePosixPath(relative))
        conf = root / "server/share/conf"
        if conf.exists():
            current = root
            for part in ("server", "share", "conf"):
                current /= part
                _stat_without_link(current, str(current.relative_to(root)))
            for path in conf.iterdir():
                relative = PurePosixPath("server/share/conf") / path.name
                if package_for(relative) == "contenido":
                    walk(path, relative)
    for package in result:
        result[package].sort(key=str)
    return result


def _snapshot_id(packages: dict) -> str:
    payload = json.dumps(packages, ensure_ascii=True, sort_keys=True, separators=(",", ":")).encode("ascii")
    return hashlib.sha256(payload).hexdigest()


def inventory(root: Path, packages=PACKAGES) -> dict:
    paths = collect_paths(root, packages)
    data = {}
    for package, entries in paths.items():
        records = []
        for relative in entries:
            size, digest = _stream_file(root, relative)
            record = {"path": str(relative), "size": size, "sha256": digest}
            if relative.suffix.casefold() == ".lib":
                record["dependency"] = "windows-local-binary"
            records.append(record)
        data[package] = {"files": records, "file_count": len(records), "bytes": sum(row["size"] for row in records)}
    return _manifest(data)


def _manifest(data: dict) -> dict:
    return {
        "format": FORMAT,
        "origin": "working-tree-including-untracked-files",
        "snapshot_id": _snapshot_id(data),
        "packages": data,
        "notes": [
            "Paquetes locales; las bibliotecas Windows .lib no implican permiso de distribución pública.",
            "Se conservan los avisos de terceros presentes en los árboles seleccionados.",
            "No incluye bases, dumps SQL, credenciales, configuración privada ni instalación Android/SDK.",
            "zstd/build/cmake y FreeType/builds son fuentes de construcción conservadas; no son resultados compilados.",
            "El esquema/seed SQL no está incluido: preparar un esquema limpio antes de desplegar otra base.",
        ],
    }


def validate_manifest(manifest: dict) -> None:
    if not isinstance(manifest, dict) or manifest.get("format") != FORMAT:
        raise SnapshotError("Formato de manifiesto desconocido.")
    packages = manifest.get("packages")
    if not isinstance(packages, dict) or not packages or not set(packages) <= set(PACKAGES):
        raise SnapshotError("Selección de paquetes inválida en el manifiesto.")
    seen = set()
    for package, data in packages.items():
        if not isinstance(data, dict) or not isinstance(data.get("files"), list):
            raise SnapshotError("Lista de archivos inválida.")
        total = 0
        for row in data["files"]:
            if not isinstance(row, dict):
                raise SnapshotError("Entrada inválida.")
            relative = safe_relative(row.get("path"))
            if package_for(relative) != package:
                raise SnapshotError("Archivo fuera de la selección permitida: %s" % relative)
            key = str(relative).casefold()
            if key in seen:
                raise SnapshotError("Archivo duplicado en el manifiesto: %s" % relative)
            seen.add(key)
            if type(row.get("size")) is not int or row["size"] < 0 or not isinstance(row.get("sha256"), str) or not re.fullmatch(r"[a-f0-9]{64}", row["sha256"]):
                raise SnapshotError("Tamaño o SHA256 inválido: %s" % relative)
            total += row["size"]
        if data.get("file_count") != len(data["files"]) or data.get("bytes") != total:
            raise SnapshotError("Totales del manifiesto incoherentes.")
    if manifest.get("snapshot_id") != _snapshot_id(packages):
        raise SnapshotError("Identificador del manifiesto incoherente.")


def verify_tree(root: Path, manifest: dict) -> dict:
    validate_manifest(manifest)
    selected = collect_paths(root, manifest["packages"])
    for package, data in manifest["packages"].items():
        expected = {row["path"] for row in data["files"]}
        actual = {str(path) for path in selected[package]}
        if actual != expected:
            raise SnapshotError("La selección cambió: %s (añadidos %d; eliminados %d)." % (package, len(actual - expected), len(expected - actual)))
        for row in data["files"]:
            size, digest = _stream_file(root, safe_relative(row["path"]))
            if size != row["size"] or digest != row["sha256"]:
                raise SnapshotError("Contenido modificado: %s" % row["path"])
    return manifest


def _output_path(root: Path, path: Path) -> Path:
    destination = path.absolute()
    delivery = (root / PROJECT / "entregas").absolute()
    try:
        destination.relative_to(delivery)
    except ValueError as error:
        raise SnapshotError("La salida debe estar dentro de proyecto-multiplataforma/entregas.") from error
    # Do not follow a pre-existing output-directory junction or a '..' escape.
    if ".." in destination.parts:
        raise SnapshotError("La salida no admite segmentos '..'.")
    current = root.absolute()
    for part in destination.relative_to(current).parts:
        current /= part
        if current.exists() or current.is_symlink():
            _stat_without_link(current, "salida/" + part)
    return destination


def write_inventory(root: Path, path: Path, manifest: dict) -> Path:
    validate_manifest(manifest)
    path = _output_path(root, path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".partial")
    _output_path(root, temporary)
    try:
        temporary.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)
    return path


def _zip_info(name: str) -> zipfile.ZipInfo:
    info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    info.create_system = 3
    info.external_attr = 0o100644 << 16
    info.compress_type = zipfile.ZIP_DEFLATED
    return info


def export_packages(root: Path, destination: Path, manifest: dict | None = None, packages=PACKAGES) -> list[Path]:
    if manifest is None:
        return _capture_packages(root, destination, packages)
    validate_manifest(manifest)
    # Verify before replacing any deliverable; a caller-supplied stale manifest is rejected.
    verify_tree(root, manifest)
    destination = _output_path(root, destination)
    destination.mkdir(parents=True, exist_ok=True)
    outputs = []
    for package, data in manifest["packages"].items():
        subset = dict(manifest)
        subset["packages"] = {package: data}
        subset["snapshot_id"] = _snapshot_id(subset["packages"])
        path = _output_path(root, destination / ("metin2-%s-%s.zip" % (package, subset["snapshot_id"][:12])))
        temporary = path.with_name(path.name + ".partial")
        _output_path(root, temporary)
        try:
            with zipfile.ZipFile(temporary, "w", allowZip64=True) as archive:
                for row in data["files"]:
                    with archive.open(_zip_info(row["path"]), "w", force_zip64=True) as sink:
                        size, digest = _stream_file(root, safe_relative(row["path"]), sink)
                    if size != row["size"] or digest != row["sha256"]:
                        raise SnapshotError("El árbol cambió durante la exportación: %s" % row["path"])
                archive.writestr(_zip_info(MANIFEST_NAME), json.dumps(subset, ensure_ascii=False, sort_keys=True, indent=2).encode("utf-8") + b"\n")
            temporary.replace(path)
            outputs.append(path)
        finally:
            temporary.unlink(missing_ok=True)
    write_inventory(root, destination / "inventario.json", manifest)
    return outputs


def _capture_packages(root: Path, destination: Path, packages=PACKAGES) -> list[Path]:
    """Hash the exact bytes being archived in one pass over the source files.

    File/ancestor checks remain in _stream_file. A package receives its final
    name only after all its files and its manifest have been written and closed.
    Unlike inventory + verify + copy, this does not read gigabytes three times.
    """
    paths = collect_paths(root, packages)
    destination = _output_path(root, destination)
    destination.mkdir(parents=True, exist_ok=True)
    outputs, data = [], {}
    for package, entries in paths.items():
        temporary = _output_path(root, destination / (".capture-%s-%s.zip.partial" % (package, uuid.uuid4().hex)))
        records = []
        try:
            with zipfile.ZipFile(temporary, "x", allowZip64=True) as archive:
                for number, relative in enumerate(entries, 1):
                    with archive.open(_zip_info(str(relative)), "w", force_zip64=True) as sink:
                        size, digest = _stream_file(root, relative, sink)
                    row = {"path": str(relative), "size": size, "sha256": digest}
                    if relative.suffix.casefold() == ".lib":
                        row["dependency"] = "windows-local-binary"
                    records.append(row)
                    if number % 2000 == 0:
                        print("Capturando %s: %d/%d archivos" % (package, number, len(entries)), flush=True)
                data[package] = {"files": records, "file_count": len(records), "bytes": sum(row["size"] for row in records)}
                subset = _manifest({package: data[package]})
                validate_manifest(subset)
                if collect_paths(root, (package,))[package] != entries:
                    raise SnapshotError("La selección cambió durante la captura: %s" % package)
                archive.writestr(_zip_info(MANIFEST_NAME), json.dumps(subset, ensure_ascii=False, sort_keys=True, indent=2).encode("utf-8") + b"\n")
            path = _output_path(root, destination / ("metin2-%s-%s.zip" % (package, subset["snapshot_id"][:12])))
            temporary.replace(path)
            outputs.append(path)
        finally:
            temporary.unlink(missing_ok=True)
    write_inventory(root, destination / "inventario.json", _manifest(data))
    return outputs


def verify_archive(path: Path) -> dict:
    try:
        with zipfile.ZipFile(path) as archive:
            names = archive.namelist()
            if len({name.casefold() for name in names}) != len(names) or names.count(MANIFEST_NAME) != 1:
                raise SnapshotError("Entradas duplicadas o manifiesto ausente en el ZIP.")
            if archive.getinfo(MANIFEST_NAME).file_size > 64 * 1024 * 1024:
                raise SnapshotError("Manifiesto ZIP demasiado grande.")
            manifest = json.loads(archive.read(MANIFEST_NAME))
            validate_manifest(manifest)
            expected = {row["path"]: row for data in manifest["packages"].values() for row in data["files"]}
            if set(names) != set(expected) | {MANIFEST_NAME}:
                raise SnapshotError("El ZIP contiene archivos no declarados o le faltan archivos.")
            for name, row in expected.items():
                info = archive.getinfo(name)
                if info.file_size != row["size"] or stat.S_ISLNK(info.external_attr >> 16):
                    raise SnapshotError("Tamaño o tipo de entrada ZIP inválido: %s" % name)
                digest = hashlib.sha256()
                with archive.open(name) as source:
                    for chunk in iter(lambda: source.read(CHUNK_SIZE), b""):
                        digest.update(chunk)
                if digest.hexdigest() != row["sha256"]:
                    raise SnapshotError("SHA256 incorrecto dentro del ZIP: %s" % name)
            return manifest
    except (OSError, ValueError, zipfile.BadZipFile, KeyError) as error:
        raise SnapshotError("No se pudo verificar el ZIP.") from error


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="command", required=True)
    default_root = Path(__file__).resolve().parents[2]
    for command in ("inventory", "export", "verify"):
        command_parser = subparsers.add_parser(command)
        command_parser.add_argument("--root", type=Path, default=default_root, help="Raíz metin2-local; nunca se escribe en el juego.")
        if command == "verify":
            command_parser.add_argument("manifest", type=Path, help="inventario.json o paquete .zip")
            command_parser.add_argument("--against-tree", action="store_true", help="Además del ZIP, comprobar el árbol de trabajo actual.")
        else:
            command_parser.add_argument("--package", choices=(*PACKAGES, "all"), default="all")
            command_parser.add_argument("--output", type=Path, help="Archivo JSON (inventory) o carpeta (export), dentro de entregas.")
    args = parser.parse_args(argv)
    try:
        root = args.root.absolute()
        if args.command == "verify":
            if args.manifest.suffix.casefold() == ".zip":
                result = verify_archive(args.manifest)
                if args.against_tree:
                    verify_tree(root, result)
            else:
                result = json.loads(args.manifest.read_text(encoding="utf-8"))
                verify_tree(root, result)
            print("OK verificación: %s" % result["snapshot_id"])
        else:
            packages = PACKAGES if args.package == "all" else (args.package,)
            delivery = root / PROJECT / "entregas"
            if args.command == "inventory":
                result = inventory(root, packages)
                output = write_inventory(root, args.output or delivery / "inventario.json", result)
                print("Inventario: %s" % output.relative_to(root))
            else:
                for output in export_packages(root, args.output or delivery, packages=packages):
                    print("Paquete local: %s" % output.relative_to(root))
                result = json.loads(((args.output or delivery)/"inventario.json").read_text(encoding="utf-8"))
            for name, data in result["packages"].items():
                print("%s: %d archivos; %d bytes" % (name, data["file_count"], data["bytes"]))
        return 0
    except (SnapshotError, OSError, ValueError) as error:
        print("ERROR: %s" % error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
