# Argon binary releases

Version tags matching `v*` build and publish compiler archives for Linux x64, macOS Intel, macOS Apple Silicon, and Windows x64. Each archive contains:

- `bin/argonc` and `bin/argon-lex`
- Argon's native runtime libraries in `lib/`
- The Argon standard library in `share/argon/stdlib/`
- The LLVM backend runtime (bundled as shared libraries where supported and statically linked on Windows)

The compiler resolves its runtime and standard-library files relative to its own installation directory, so the archive can be extracted anywhere. LLVM does not need to be installed separately.

## Build a native executable

Native executable linking uses a platform C++ linker driver. Set `ARGON_CXX` to its executable path if it is not available as `clang++` on `PATH`; the standard `CXX` environment variable is also honored. The compiler's LLVM backend and LLVM runtime are included in the archive, but platform SDKs and system development libraries remain platform responsibilities (for example, the Windows SDK or macOS Command Line Tools).

```sh
./bin/argonc program.argon -o program
```

On Windows, run `bin\\argonc.exe` and provide an available native C++ linker driver through `ARGON_CXX` when needed.

## Publish a release

Push a version tag after merging the release workflow:

```sh
git tag v0.1.0
git push origin v0.1.0
```

GitHub Actions builds all four archives, runs the test suite, verifies the installed compiler from outside the checkout, generates SHA-256 checksums, and attaches the assets to the matching GitHub Release. The workflow can also be run manually to validate packaging without publishing a release.