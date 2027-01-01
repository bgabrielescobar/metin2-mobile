# Metin2 Mobile

Metin2 Mobile brings the PC MMORPG to Android with landscape touch controls. This repository contains the Android client and the C++ server that runs the game world. You can create a character, explore the world, fight alongside other players, trade equipment and take part in guild wars using touch controls.

[What's New](#whats-new) · [Gameplay](#gameplay) · [Touch controls](#touch-controls) · [Build the client](#build-the-client) · [Build the server](#build-the-server) · [Test results](#test-results) · [Project layout](#project-layout)

![The A1 shoreline, docks and touch interface on a POCO M5](docs/images/jade-a1-poco.png)

*The A1 shoreline on a POCO M5 running client 1.0.310 at 2408 × 1080.*

## What's New

### 1.0.311 · Guild wars

- Open **Adventure → Wars** to check guild rankings, inspect an opponent’s roster and issue a challenge. The match scoreboard tracks progress during a fight.
- The [guild ladder](server-src/src/game/GuildLadder.cpp), [squad AI](server-src/src/game/SquadAI.cpp) and [war systems](server-src/src/game/WarSystems.cpp) now ship in this repository alongside the [Android interface](plataformas/android/WarUi.inc).
- A protocol client completed a match. The new Wars interface still needs a physical device test.

### 1.0.310 · Water, shadows and portals

- Water blends between 30 animation frames while preserving the original wave cycle and shoreline transparency.
- Terrain lighting now applies to fallback textures. Character shadows stop at the edge of their projection.
- The red glow in the Mist Forest portal is visible again on both the emulator and the POCO M5.

## Gameplay

Choose an empire and a class, then enter the world through a server channel. A typical first session starts in town. Talk to an NPC, accept a quest, head outside to fight enemies, then return with loot to sell, store or use to improve your equipment.

| System | What you can do |
| --- | --- |
| Characters | Play a Warrior, Ninja, Sura or Shaman. Allocate attributes, equip weapons and armor, and develop class skills. |
| Exploration | Navigate using the atlas and minimap, travel through portals, ride mounts and explore areas such as Thunder Mountain and the Demon Tower. |
| Combat | Chain melee attacks, launch projectiles, use skills and respond to moving targets. Challenge another player to a duel or request a rematch. |
| Economy | Trade items and Yang, split stacks, use storage, visit NPC shops and run a private shop. |
| Progression | Follow quest dialogue and journal entries, refine equipment, craft items, fish, mine and manage pets. |
| Multiplayer | Form parties, join guilds, exchange private messages and take part in guild battles. |

## Touch controls

- **Move** with the virtual stick. Use the camera area to drag the view and pinch to zoom.
- **Fight** by selecting an enemy and using the attack button or a skill shortcut. Watch the target bar and your health and mana during a combo.
- **Manage your character** through the inventory, character and skill panels. Use the journal to check quest progress.
- **Leave the world** through Settings. Open the exit menu and confirm your choice to return to the login screen.

## Build the client

To build and play, prepare the PC development workspace, compatible game data, Android dependencies and a running server. Use source files and assets that you have permission to use.

### Requirements

- Windows with Visual Studio 2022 C++ tools, Python 3.10 or later, CMake 3.22 or later, Ninja and a JDK.
- Android SDK platform 34, Build Tools 34.0.0, D8 from Build Tools 36.1.0 and an Android NDK. These are the defaults used by the build helper. Run the help command below to override paths or versions.
- A prepared CPython 3.14 Android runtime and the converted models, animations, terrain, audio and other content expected by the packaging tools.
- An Android 8.0 or newer device with OpenGL ES 3.0. The build supports ARM64 devices and x86-64 emulators.

### Workspace layout

The build helper resolves the PC workspace from the parent of this checkout. Keep the original directory names for the existing scripts.

```text
workspace/
├── client/                    PC assets and pack files
├── client-src/                Desktop source and vendor libraries
├── server/                    Compatible local server data
└── metin2-mobile/            This repository
    ├── server-src/            Server source and vendor libraries
    └── dependencias/          Local runtimes and converted resources
```

The [root CMake configuration](CMakeLists.txt) uses libsodium, Zstandard and FreeType from the desktop vendor tree. The [build helper](herramientas/build.py) expects these inputs to be available locally.

### Build and install

Run these commands in PowerShell from the repository root. Start with the shared C++ test suite.

```powershell
python herramientas/build.py --help
python herramientas/build.py core
```

For an ARM64 phone, enter the LAN address of the compatible server when prompted. Use an address reachable from the device.

```powershell
$server = Read-Host "Game server LAN address"
python herramientas/build.py android --apk --abi arm64-v8a --server-host $server
```

Omit the ABI option to build both supported architectures. The default authentication and game ports are 11000 and 11011. The optional second channel requires a matching server configuration.

The build writes a debug-signed APK to `entregas/Metin2-Base-Android.apk`. With one authorized device connected and Android platform tools on your PATH, run the following commands.

```powershell
adb devices
adb install -r -t entregas/Metin2-Base-Android.apk
```

To update an existing installation while preserving its data, use the same signing key. Keep debug builds on a trusted test network. Local dependencies, build outputs, signing keys and APKs stay outside version control.

## Build the server

The server has its own CMake project. From the repository root, run the following commands in a Visual Studio 2022 developer shell with the C++ desktop workload installed.

```powershell
cmake -S server-src -B build/server -G "Visual Studio 17 2022" -A Win32
cmake --build build/server --config Release --parallel 2
```

The build produces `game.exe`, `db.exe` and `qc.exe` in `build/server/bin/Release/`. The game process runs the world, the database process coordinates persistent state, and the quest compiler builds quest scripts. See the [server guide](server-src/README.md) for the runtime requirements.

## Test results

These measurements come from **1.0.310**. Extended stability testing on physical hardware remains open. The phone and emulator used different GPUs and workloads.

| Environment | Scenario | Result |
| --- | --- | --- |
| POCO M5 | Shoreline and portal | All 30 water animation frames, lighting, shadows and the red portal glow were observed. |
| POCO M5 | Thunder Mountain | 12 camera turns at 59.84 FPS on average. The character retained all 760 HP. |
| POCO M5 | Settings and exit | The follow-up test confirmed the transition from Settings to the exit menu and back to login. |
| Android 14 emulator | A1 town | 30 minutes and 4 seconds connected. The 61 sampled windows averaged 58.71 FPS over 173.56 seconds of measured frames. |

To run the menu and session-monitor regression checks without starting a game session, use the following commands.

```powershell
python -m unittest discover -s herramientas -p tests_portal_phone.py
python -m unittest discover -s herramientas -p tests_soak_world_guard.py
```

## Project layout

| Path | Contents |
| --- | --- |
| [compartido](compartido/) | Shared C++ gameplay, networking, world data, asset readers and tests. |
| [plataformas/android](plataformas/android/) | Android activity, native rendering, touch input, audio and mobile interface. |
| [herramientas](herramientas/) | Build helpers, resource conversion, regression checks and device automation. |
| [datos](datos/) | Item and target labels and translation data. |
| [server-src](server-src/) | Game server, database service, quest compiler and supporting libraries. |

This independent project is unaffiliated with the official Metin2 service. Game assets and trademarks remain the property of their respective owners.
