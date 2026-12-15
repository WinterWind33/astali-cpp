# astali-cpp

[![Build and test](https://github.com/WinterWind33/astali-cpp/actions/workflows/build-and-test.yml/badge.svg?branch=main)](https://github.com/WinterWind33/astali-cpp/actions/workflows/build-and-test.yml)
[![Static analysis](https://github.com/WinterWind33/astali-cpp/actions/workflows/static-analysis.yml/badge.svg?branch=main)](https://github.com/WinterWind33/astali-cpp/actions/workflows/static-analysis.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Astali v2 is a desktop application built on [tca-engine](https://github.com/WinterWind33/tca-engine), written in C++23. It is the second version of [Astali](https://github.com/WinterWind33/astali) but rewritten and enhanced in C++, in my spare time, without using AI to write the code.

## Requirements

- CMake 3.25 or newer
- A C++23 compiler: MSVC, clang-cl, GCC or Clang (CI tracks GCC 15 and LLVM 23), or Apple Clang
- [vcpkg](https://github.com/microsoft/vcpkg), used in manifest mode (`vcpkg.json`)
- On Linux, the X11/Wayland development packages that the `glfw3` port needs (see `.github/workflows/build-and-test.yml` for the exact list)

## Building

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg-root>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Debug --parallel
```

vcpkg installs the dependencies during configure. Binaries go to `bin/<Config>/`, libraries to `lib/<Config>/`, for every generator.

### Options

| Option | Default | Description |
| --- | --- | --- |
| `ASTALI_BUILD_TESTS` | `ON` when top-level | Builds the test suite and enables the vcpkg `tests` feature (Catch2). |
| `ASTALI_WARNINGS_AS_ERRORS` | `OFF` | Treats compiler warnings as errors. CI turns it on. |
| `ASTALI_CXX_STANDARD` | `23` | C++ standard to build with (`23` or `26`). |

`ASTALI_BUILD_TESTS` decides which vcpkg features get installed, so after changing it, configure into a fresh build folder (or pass `--fresh`).

## Testing

Tests use [Catch2](https://github.com/catchorg/Catch2) v3 and are registered with CTest:

```sh
ctest --test-dir build -C Debug --output-on-failure
```

In VS Code, [C++ TestMate](https://marketplace.visualstudio.com/items?itemName=matepek.vscode-catch2-test-adapter) picks up the test executables from `bin/` through the workspace settings.

## Project layout

| Path | Contents |
| --- | --- |
| `src/app` | The desktop application |
| `src/astali-core` | Core library |
| `tests/` | Catch2 test suites, one per library |
| `third-party/` | Dependencies fetched with CMake FetchContent (tca-engine) |
| `cmake/` | CMake helper modules (warnings) |
| `docs/` | Design documentation (see [docs/README.md](docs/README.md)) |

## CI

Every push runs:

- **Build and test**: Debug and Release on Windows (MSVC, clang-cl) and Linux (GCC, Clang), with warnings as errors, then the test suite through CTest. Pushes to `main` also build on macOS (Apple Clang, Release).
- **Static analysis**: a `clang-format` check on all C/C++ sources.

## License

[MIT](LICENSE)
