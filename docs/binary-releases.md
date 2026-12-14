# Swan 1.0.0 binary release

Version tags matching `v*` are published by `.github/workflows/release-external-llvm.yml` as platform-specific compiler packages. The former `.github/workflows/release.yml` workflow has been retired; only the external-LLVM workflow builds and publishes release assets.

| Platform | Compiler executable | Download |
|---|---|---|
| Windows x64 | `bin/swanc.exe` | `.zip` |
| Linux x64 | `bin/swanc` | `.tar.gz` |
| macOS Intel x64 | `bin/swanc` | `.tar.gz` |
| macOS Apple Silicon arm64 | `bin/swanc` | `.tar.gz` |

Each `swan-*` package contains the compiler, `swan-lex`, Swan runtime libraries, and the standard library in `share/swan/`. No LLVM components are included: no LLVM SDK, headers, CMake files, tools, static or shared libraries, DLLs, import libraries, or debug symbols. LLVM is a mandatory external dependency and must be installed separately. The Windows download is a ZIP containing `bin/swanc.exe`; Linux and macOS downloads are `.tar.gz` archives containing `bin/swanc`.

## Required dependency: LLVM 20

Install LLVM 20 separately on the target machine. The compiler dynamically links against LLVM, so the LLVM shared libraries must be discoverable by the operating system's dynamic loader. GitHub Actions installs LLVM only in its temporary build environment; that SDK is never copied into the staged package or release archive.

- **Windows:** install the LLVM 20 x64 distribution and add its `bin` directory to `PATH`. This provides the required LLVM DLLs and `clang++` linker driver.
- **Linux:** install the LLVM 20 runtime and Clang packages (for example, `llvm-20` and `clang-20`). Ensure the LLVM 20 library directory is visible to the dynamic loader; use the distribution's library configuration or `LD_LIBRARY_PATH` if needed.
- **macOS:** install LLVM 20 (for example, `brew install llvm@20`). Ensure its library directory is discoverable; Homebrew's standard LLVM installation path is used by the release build.

Check that the LLVM linker driver is available with:

```sh
clang++ --version
```

The compiler also needs the LLVM 20 shared runtime libraries to be installed and discoverable; the linker-driver check alone does not verify those libraries.

## Build a native executable

Native executable linking also requires the platform's C++ toolchain and SDK:

- Windows: LLVM's `clang++` plus the Windows SDK and supported MSVC build environment.
- macOS: Xcode Command Line Tools.
- Linux: a compatible C++ compiler/linker driver and system development libraries.

Set `SWAN_CXX` to select a linker driver explicitly; otherwise Swan uses `c++` on Linux/macOS and `clang++` on Windows (which must be on `PATH`).

Linux/macOS:

```sh
./bin/swanc program.swan -o program
```

Windows PowerShell:

```powershell
.\bin\swanc.exe program.swan -o program.exe
```

The compiler locates Swan's runtime and standard-library files relative to its own installation directory, so the archive can be extracted anywhere. LLVM remains a separate system dependency.

## Publish a release

Push a version tag after merging the release workflow:

```sh
git tag v1.0.0
git push origin v1.0.0
```

GitHub Actions builds all four platform packages, runs the test suite, verifies the compiler package while using the separately installed LLVM dependency, generates SHA-256 checksums, and attaches the assets to the matching GitHub Release. The workflow can also be run manually to validate packaging without publishing a release.
