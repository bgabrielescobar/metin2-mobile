# Serenia Android

**Jade** brings the Metin2 PC game world to Android. It is a landscape MMORPG client for a compatible private server. You can create a character, explore the world, fight alongside other players, trade equipment and take part in guild wars using touch controls.

[Gameplay](#gameplay) · [Touch controls](#touch-controls) · [Build the client](#build-the-client) · [Test results](#test-results) · [Project layout](#project-layout)

![The A1 shoreline, docks and touch interface on a POCO M5](docs/images/jade-a1-poco.png)

*The A1 shoreline on a POCO M5 running Jade 1.0.310 at 2408 × 1080.*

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

## Development status

The [Android manifest](plataformas/android/AndroidManifest.xml) currently identifies **Jade 1.0.311**. It adds a Wars tab with rankings, opponent rosters, challenges and match scoring. The protocol client completed a match. The new interface still needs a physical device test.

The [port tracker](AVANCE-PORT.md) reports **99/100** across 25 areas. Each area contributes up to four points. The remaining point covers performance, stability and distribution. The current build still needs an extended session on physical hardware. This score describes the tested scope and does not guarantee release readiness.

## Build the client

This repository contains the mobile client, shared code and conversion tools. A fresh clone needs an existing PC development workspace, compatible game data, Android dependencies and a reachable server. Use source files and assets that you have permission to use.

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
└── proyecto-multiplataforma/  This repository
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

## Test results

These measurements come from **1.0.310**. The phone and emulator used different GPUs and workloads.

| Environment | Scenario | Result |
| --- | --- | --- |
| POCO M5 | [Shoreline and portal](HITO-359.md) | All 30 water animation frames, lighting, shadows and the red portal glow were observed. |
| POCO M5 | [Thunder Mountain](HITO-361.md) | 12 camera turns at 59.84 FPS on average. The character retained all 760 HP. |
| POCO M5 | [Settings and exit](HITO-362.md) | The follow-up test confirmed the transition from Settings to the exit menu and back to login. |
| Android 14 emulator | [A1 town](HITO-358.md) | 30 minutes and 4 seconds connected. The 61 sampled windows averaged 58.71 FPS over 173.56 seconds of measured frames. |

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
| [AVANCE-PORT.md](AVANCE-PORT.md) | Scoring criteria, current progress and milestone reports in Spanish. |

Historical reports may refer to screenshots, logs and APKs stored only in the development workspace. This independent project is unaffiliated with the official Metin2 service. Game assets and trademarks remain the property of their respective owners.
