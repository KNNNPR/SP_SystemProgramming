# TextEditor

A C++17 and Qt 6 text editor with background saving.

## Build and run

Requires CMake, a C++17 compiler, and Qt 6 with Widgets and Print Support.
Run the commands from the repository root.

**Linux**

```sh
cmake -S . -B build
cmake --build build --parallel
./build/TextEditor
```

**Windows (Visual Studio 2022, x64)**

In PowerShell, set `$Qt` to your installed Qt 6 MSVC x64 kit.

```powershell
$Qt = "C:\Qt\6.12.1\msvc2022_64"
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$Qt"
cmake --build build-win --config Release --parallel
$env:Path = "$Qt\bin;$env:Path"
.\build-win\Release\TextEditor.exe
```

## Systems programming features

- Each window saves on its own `QThread`, so different files can be written in parallel.
- A `QMutex` protects the pending snapshot. While one write is in progress, only the latest pending request is kept.
- Queued Qt signals deliver save results back to the GUI thread.
- `QSaveFile` replaces the destination only after a successful write.
- A `QTimer` automatically saves changes to named files. The current test interval is 5 seconds.

See [SaveWorker.cpp](src/SaveWorker.cpp) for the worker and mutex logic.
