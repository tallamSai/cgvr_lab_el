# REALITY SHIFT

A single-player, first-person puzzle game for Windows. Escape three experimental chambers by switching view modes, reshaping objects and using them to solve physical puzzles.

## Build and run

Use Windows x64, MSVC Build Tools with the Desktop development with C++ workload, CMake and Ninja, and Python 3.12 with Jinja2. The game requires an OpenGL 4.5 Core-capable GPU. Run these commands from the repository root in PowerShell.

```powershell
python "tools/fetch.py"
python "tools/fetch.py" --fetch
& ".\build.cmd" Release
& ".\build\Release\RealityShift.exe"
```

The first command lists the locked dependency sizes. The second downloads those dependencies into the local build cache. See the [build guide](docs/BUILD.md) for interpreter configuration and Debug builds.

## Controls

- **WASD** moves and the **mouse** looks. **Tab** toggles mouse capture, and **Esc** opens the pause menu.
- **Q** selects Normal view. **1-4** select Wire, Thermal, X-ray and Depth.
- **E** interacts, picks up or places an object. **F** starts or finishes reshaping. Use the **mouse wheel** to resize or stretch, or **M** to change shape when the object supports it.
- **H** gives a puzzle hint. **F11** toggles fullscreen.

## Project links

- [Manual tests and walkthrough](docs/MANUAL_TEST.md)
- [Asset sources and credits](ASSETS_MANIFEST.md)
- [Third-party library licenses](docs/third-party-licenses/)
- [Development progress](docs/PROGRESS.md)
