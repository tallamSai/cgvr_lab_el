# Windows x64 build

From PowerShell in the project directory, run `& ".\build.cmd" Debug` or `& ".\build.cmd" Release`. Launch with `& ".\build\Debug\RealityShift.exe"` or `& ".\build\Release\RealityShift.exe"`. Both configurations share the source cache. Resource lookup starts at the executable, so the working directory can be elsewhere.

On a new checkout, run `python "tools/fetch.py"` to review sizes, then `python "tools/fetch.py" --fetch`. Set `REALITY_PYTHON` to the absolute interpreter path if using another Windows installation of Python 3.12 with Jinja2. The build locates the MSVC x64 tools with vswhere. GLAD uses the XML shipped with the locked generator.

The repository and all caches can move together. After a folder rename use a fresh CMake build and FetchContent binary cache because CMake caches absolute paths. Keep the downloaded archives for an offline rebuild.
