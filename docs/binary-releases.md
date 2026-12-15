# Swan 1.0.0 binary release

Version tags matching `v*` are published by `.github/workflows/release-external-llvm.yml` as platform-specific compiler packages. The former `.github/workflows/release.yml` workflow has been retired; only the external-LLVM workflow builds and publishes release assets.

| Platform | Compiler executable | Download |
|---|---|---|
| Linux x64 | `bin/swanc` | `.tar.gz` |
| macOS Apple Silicon arm64 | `bin/swanc` | `.tar.gz` |

Each `swan-*` package contains the compiler, `swan-lex`, Swan runtime libraries, and the standard library in `share/swan/`. No LLVM components are included: no LLVM SDK, headers, CMake files, tools, static or shared libraries, DLLs, import libraries, or debug symbols. LLVM is a mandatory external dependency and must be installed separately. Linux and macOS downloads are `.tar.gz` archives containing `bin/swanc`. Windows and Intel macOS builds are temporarily unavailable while their LLVM toolchain setup is being reworked; they are planned for future support.

## Required dependency: LLVM 20

Install LLVM 20 separately on the target machine. The compiler dynamically links against LLVM, so the LLVM shared libraries must be discoverable by the operating system's dynamic loader. GitHub Actions installs LLVM only in its temporary build environment; that SDK is never copied into the staged package or release archive.

- **Linux:** install the LLVM 20 runtime and Clang packages (for example, `llvm-20` and `clang-20`). Ensure the LLVM 20 library directory is visible to the dynamic loader; use the distribution's library configuration or `LD_LIBRARY_PATH` if needed.
- **macOS Apple Silicon:** install LLVM 20 (for example, `brew install llvm@20`). Ensure its library directory is discoverable.

Check that the LLVM linker driver is available with:

```sh
clang++ --version
```

The compiler also needs the LLVM 20 shared runtime libraries to be installed and discoverable; the linker-driver check alone does not verify those libraries.

## Build a native executable

Native executable linking also requires the platform's C++ toolchain and SDK:

- macOS: Xcode Command Line Tools.
- Linux: a compatible C++ compiler/linker driver and system development libraries.

Set `SWAN_CXX` to select a linker driver explicitly; otherwise Swan uses `c++` on Linux/macOS.

Linux/macOS:

```sh
./bin/swanc program.swan -o program
```

The compiler locates Swan's runtime and standard-library files relative to its own installation directory, so the archive can be extracted anywhere. LLVM remains a separate system dependency.

## Publish a release

Push a version tag after merging the release workflow:

```sh
git tag v1.0.0
git push origin v1.0.0
```

GitHub Actions builds the Linux x64 and macOS Apple Silicon packages, runs the test suite, verifies the compiler package while using the separately installed LLVM dependency, generates SHA-256 checksums, and attaches the assets to the matching GitHub Release. The workflow can also be run manually to validate packaging without publishing a release.
