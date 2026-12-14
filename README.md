# Swan

Swan is an indentation-based, statically typed programming language for building applications and systems software. Its compiler is **`swanc`**, and source files use the **`.swan`** extension.

## Why choose Swan?

- **Readable source:** indentation defines blocks, making control flow clear without braces or redundant terminators.
- **A typed foundation:** parsing, semantic analysis, typed intermediate representations, and verification are distinct compiler stages.
- **Ownership-aware execution:** lifetime analysis, borrowing, and deterministic cleanup are built into the compiler architecture.
- **Structured optimization:** transformations operate on explicit representations and are checked at stage boundaries.
- **Native compilation:** `swanc` lowers Swan IR directly through LLVM to native object code and executables; it does not transpile Swan source into C.
- **Application and systems scope:** Swan is designed to support application interfaces alongside performance-sensitive components.

## Compiler

```sh
swanc program.swan
swanc --version
swanc --help
```

The lexer utility is `swan-lex`.

## Binary releases

Version tags will publish [GitHub Releases](https://github.com/lukasbia/swan-lang/releases) provide prebuilt archives for Linux x64, macOS Intel, macOS Apple Silicon, and Windows x64. The archives include only the Swan compiler, Swan runtime libraries, and standard library. **LLVM 20 is a separate prerequisite and must be installed by the user**; LLVM shared libraries and tools are not bundled. Creating native executables also requires a compatible platform C++ linker driver and the platform SDK. See [binary release details](docs/binary-releases.md).

## Development status

Swan is actively developed. The repository includes its lexer, parser, semantic analysis, typed intermediate representations, ownership and lifetime planning, optimization stages, LLVM backend, runtime, and UI foundations. Some planned compiler stages and production guarantees remain under development.

## Learning

See [LEARNING_GUIDE.md](LEARNING_GUIDE.md) for language syntax, compiler architecture, libraries, and examples.
