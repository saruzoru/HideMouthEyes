# Hide mouth + eyes

SKSE plugin for Skyrim SE/AE. Hides an actor's head (face parts and head-slot armor) while the camera is inside it,
for example when a wall pushes the third-person camera into the player's head. Settings in
`SKSE/Plugins/HideMouthEyes.ini` or, with SKSE Menu Framework, in game (F1).

## Build

Requirements: Visual Studio 2022 (C++ desktop workload), CMake 3.25+, Ninja, vcpkg packages for the
`x64-windows-static-md` triplet: `spdlog`, `fmt`, `directxtk`, `directxmath`, `rapidcsv`.

1. Clone [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) v16.7.0 into `extern/CommonLibSSE-NG`
   (or pass `-DHME_COMMONLIB_DIR=<path>`).
2. From a VS x64 developer prompt:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build --target HideMouthEyes
```

Output: `build/HideMouthEyes.dll`. Install layout:

```
SKSE/Plugins/HideMouthEyes.dll
SKSE/Plugins/HideMouthEyes.ini        (from HideMouthEyes.ini)
```

## License

Copyright (C) 2026 Saruzoru

GPL-3.0-or-later. See [LICENSE](LICENSE). This program is distributed without any warranty.
Statically links CommonLibSSE-NG (GPL-3.0-or-later).
