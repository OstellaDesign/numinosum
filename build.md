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

The release profile produces `build/onefile/numinosum.exe`. The worker test covers computation and cancellation. To check the native renderer, open Studio, let a system finish computing, orbit and zoom the point cloud, and export the canvas as a PNG. Open the PNG to verify the visible result.
