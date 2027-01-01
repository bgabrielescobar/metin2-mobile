# Metin2 Mobile server

This directory contains a source snapshot of the local server used with the Android client. It includes local development changes based on [m2dev-server-src](https://github.com/d1str4ught/m2dev-server-src/tree/21519899adf6ade7937d71b1d9d886d502762a3b). The original repositories and running installation are maintained separately.

## Build

Follow the [Windows build instructions](../README.md#build-the-server). The CMake project uses C++20 and C17. Its dependencies include MariaDB Connector/C, libsodium and spdlog. License and attribution files for the bundled libraries are kept with their sources.

| Component | Responsibility |
| --- | --- |
| [game](src/game/) | Authentication, world simulation, combat, trades, guilds and NPC behavior. |
| [db](src/db/) | Persistence and coordination with a separately configured database. |
| [qc](src/qc/) | Quest compilation. |
| [common](src/common/) | Protocol definitions and shared game data types. |

## Running a development world

Use a separate development environment with matching map data, quests, item and NPC definitions, a compatible database schema and private channel configuration. The source snapshot excludes live account data, database dumps, passwords, logs, operational configuration and production binaries. Building the executables alone does not provision a game world.

The administration password has no built-in default in this copy. The password check stays disabled until an administrator supplies a nonempty value in private configuration. Keep administrative interfaces off public networks. Do not commit runtime credentials to this repository.
