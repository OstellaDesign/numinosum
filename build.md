# Build Numinosum on Windows

Use x64 Visual Studio Developer PowerShell with MSVC, the Windows SDK, CMake 3.24 or newer, and Ninja. Extract `numinosum-dependency-source.zip` and follow its README to prepare the Qt 6.12.1 static SDK.

From the source root, set `$qt` to the SDK install directory, then configure and build.

```powershell
$qt = 'C:/path/to/static-qt-sdk'
$stb = (Resolve-Path -LiteralPath 'third_party/stb').Path
cmake -S sources/FERRUM/COMPLETE/numinosum -B build/onefile -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
  -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF `
  -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF `
  "-DCMAKE_PREFIX_PATH=$qt" `
  "-DQt6_DIR=$qt/lib/cmake/Qt6" `
  "-DARMISTICE_STB_INCLUDE_DIR=$stb" `
  -DNUMINOSUM_STATIC=ON `
  -DARMISTICE_PORTABLE_DEFAULT=ON `
  -DARMISTICE_CORE_RESOURCE_PROFILE=EXTERNAL `
  -DARMISTICE_CANONICAL_PATH_FALLBACK=OFF `
  -DARMISTICE_PUBLISH_ARTIFACTS=OFF `
  -DARMISTICE_PUBLIC_BUILD_PATHS=ON `
  -DARMISTICE_MIND=OFF `
  -DARMISTICE_DIFFUSION=OFF `
  -DBUILD_TESTING=ON
cmake --build build/onefile
ctest --test-dir build/onefile --output-on-failure --no-tests=error
```

The release profile produces `build/onefile/numinosum.exe`. The worker test covers computation and cancellation. To check the desktop OpenGL renderer, open NUMINOSUM, let a system finish computing, and orbit the sculpture. Export a PNG and reopen it to verify the embedded scene.

## Windows CI checks

GitHub Actions builds with x64 MSVC and the shared Qt 6.8.3 SDK with Qt SVG
and Qt Image Formats, then runs every registered CTest test. The static
Qt 6.12.1 procedure above covers the one-file release profile.

To match CI locally, point `$qt` at the shared SDK, use `build/ci` throughout,
set `-DNUMINOSUM_STATIC=OFF` and omit `-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded`.
Add `$qt/bin` to `PATH` before running `ctest`.

## Desktop fonts and testing

The executable includes Inter, Cinzel Bold and JetBrains Mono Regular. Their SIL Open Font License notices are in [the font directory](sources/FERRUM/CORE/resources/fonts). The Windows icon is embedded in the executable. Keep `ARMISTICE_QA_HOOKS=OFF` for distribution. For local coverage, enable that option and run `numinosum.exe --studio-check <output-directory>` from a desktop session with a desktop OpenGL 3.3 driver and FFmpeg with `libx264` on PATH.
