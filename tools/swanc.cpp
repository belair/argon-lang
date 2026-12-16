#include "swanc/Compiler.hpp"
#include "swanc/llvm/LLVMIR.hpp"
#include "swanc/pipeline/Stages.hpp"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

#include <llvm/Config/llvm-config.h>
#if __has_include(<llvm/TargetParser/Triple.h>)
#include <llvm/TargetParser/Triple.h>
#else
#include <llvm/ADT/Triple.h>
#endif

#ifndef SWAN_VERSION
#define SWAN_VERSION "0.1.0"
#endif

namespace {

enum class OutputMode { Check, Object, LLVMIR, Executable };

struct Options {
    OutputMode mode{OutputMode::Check};
    std::string outputPath;
    std::string targetTriple;
    std::string cpu;
    std::vector<std::string> moduleSearchPaths;
    unsigned optimizationLevel{2};
    std::vector<std::string> sources;
};

void printUsage(std::ostream& output) {
    output << "Usage: swanc [options] <source.swan>\n"
              "Options:\n"
              "  -h, --help             Show this help\n"
              "  --version              Show compiler version\n"
              "  -O0 .. -O3             Set optimization level\n"
              "  -c, --emit-object      Emit a native object file\n"
              "  --emit-llvm            Emit textual LLVM IR\n"
              "  -o <path>              Set output path (executable by default)\n"
              "  --target <triple>      Select LLVM target triple\n"
              "  --cpu <name>           Select target CPU\n"
              "  -I <directory>         Add a module search directory\n"
              "With no output option, swanc validates the compiler pipeline only.\n";
}

bool parseOptions(int argc, char** argv, Options& options, bool& showHelp, bool& showVersion) {
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h") {
            showHelp = true;
        } else if (argument == "--version") {
            showVersion = true;
        } else if (argument == "-c" || argument == "--emit-object") {
            options.mode = OutputMode::Object;
        } else if (argument == "--emit-llvm") {
            options.mode = OutputMode::LLVMIR;
        } else if (argument == "-o" || argument == "--target" || argument == "--cpu" ||
                   argument == "-I" || argument == "--module-path") {
            if (index + 1 >= argc) {
                std::cerr << "swanc: missing value for '" << argument << "'\n";
                return false;
            }
            const std::string value = argv[++index];
            if (argument == "-o") options.outputPath = value;
            else if (argument == "--target") options.targetTriple = value;
            else if (argument == "--cpu") options.cpu = value;
            else options.moduleSearchPaths.push_back(value);
        } else if (argument.size() == 3 && argument[0] == '-' &&
                   argument[1] == 'O' && argument[2] >= '0' && argument[2] <= '3') {
            options.optimizationLevel = static_cast<unsigned>(argument[2] - '0');
        } else if (!argument.empty() && argument.front() == '-') {
            std::cerr << "swanc: unexpected option '" << argument << "'\n";
            return false;
        } else {
            options.sources.push_back(argument);
        }
    }

    if (options.mode == OutputMode::Check && !options.outputPath.empty())
        options.mode = OutputMode::Executable;
    if (showHelp || showVersion) return true;
    if (options.sources.empty()) {
        std::cerr << "swanc: no source files were provided\n";
        return false;
    }
    if (options.mode != OutputMode::Check && options.sources.size() != 1) {
        std::cerr << "swanc: native output currently requires exactly one source file\n";
        return false;
    }
    return true;
}

swanc::ir::OptimizationLevel irOptimizationLevel(unsigned level) {
    if (level == 0) return swanc::ir::OptimizationLevel::None;
    if (level == 1) return swanc::ir::OptimizationLevel::Basic;
    return swanc::ir::OptimizationLevel::Aggressive;
}

std::filesystem::path resolveExecutablePath(const char* fallback) {
#ifdef _WIN32
    std::vector<wchar_t> buffer(32768);
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length > 0 && length < buffer.size())
        return std::filesystem::path(std::wstring(buffer.data(), length));
#elif defined(__APPLE__)
    std::uint32_t size = 0;
    (void)_NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::vector<char> buffer(size);
        if (_NSGetExecutablePath(buffer.data(), &size) == 0) {
            std::error_code error;
            auto resolved = std::filesystem::weakly_canonical(buffer.data(), error);
            if (!error) return resolved;
            return std::filesystem::path(buffer.data());
        }
    }
#else
    std::vector<char> buffer(4096);
    const auto length = readlink("/proc/self/exe", buffer.data(), buffer.size());
    if (length > 0 && static_cast<std::size_t>(length) < buffer.size())
        return std::filesystem::path(std::string(buffer.data(), static_cast<std::size_t>(length)));
#endif
    if (fallback && *fallback) {
        std::error_code error;
        auto resolved = std::filesystem::absolute(fallback, error);
        if (!error) return resolved.lexically_normal();
    }
    return {};
}
std::string findRuntimeLibrary(const std::filesystem::path& executablePath) {
    std::vector<std::filesystem::path> candidates;
    if (const char* configured = std::getenv("SWAN_RUNTIME_LIBRARY"))
        if (*configured) candidates.emplace_back(configured);
    // Prefer the relocatable package layout over build-tree and configure-time
    // absolute paths, otherwise a developer checkout can mask packaging bugs.
#ifdef SWAN_RUNTIME_LIBRARY_FILENAME
    if (!executablePath.empty()) {
        const auto& executable = executablePath;
        if (!executable.empty()) {
#ifdef SWAN_INSTALL_LIBDIR
            candidates.push_back(executable.parent_path().parent_path() /
                SWAN_INSTALL_LIBDIR / SWAN_RUNTIME_LIBRARY_FILENAME);
#endif
        }
    }
#endif
#ifdef SWAN_RUNTIME_LIBRARY_PATH
    candidates.emplace_back(SWAN_RUNTIME_LIBRARY_PATH);
#endif
#ifdef SWAN_INSTALL_RUNTIME_LIBRARY_PATH
    candidates.emplace_back(SWAN_INSTALL_RUNTIME_LIBRARY_PATH);
#endif
    for (const auto& candidate : candidates) {
        std::error_code error;
        if (std::filesystem::is_regular_file(candidate, error) && !error)
            return std::filesystem::absolute(candidate).lexically_normal().string();
    }
    return {};
}

std::string findUiRuntimeLibrary(const std::filesystem::path& executablePath) {
    std::vector<std::filesystem::path> candidates;
    if (const char* configured = std::getenv("SWAN_UI_RUNTIME_LIBRARY"))
        if (*configured) candidates.emplace_back(configured);
#ifdef SWAN_UI_RUNTIME_LIBRARY_FILENAME
    if (!executablePath.empty()) {
        const auto& executable = executablePath;
        if (!executable.empty()) {
#ifdef SWAN_INSTALL_LIBDIR
            candidates.push_back(executable.parent_path().parent_path() /
                SWAN_INSTALL_LIBDIR / SWAN_UI_RUNTIME_LIBRARY_FILENAME);
#endif
        }
    }
#endif
#ifdef SWAN_UI_RUNTIME_LIBRARY_PATH
    candidates.emplace_back(SWAN_UI_RUNTIME_LIBRARY_PATH);
#endif
    for (const auto& candidate : candidates) {
        std::error_code error;
        if (std::filesystem::is_regular_file(candidate, error) && !error)
            return std::filesystem::absolute(candidate).lexically_normal().string();
    }
    return {};
}

void printDiagnostics(const std::string& filename,
                      const swanc::CompilationResult& result) {
    for (const auto& diagnostic : result.diagnostics) {
        const std::string& sourceName = diagnostic.filename.empty()
            ? filename : diagnostic.filename;
        std::cerr << sourceName << ':' << diagnostic.location.line << ':'
                  << diagnostic.location.column << ": error: ["
                  << swanc::compilationStageName(diagnostic.stage) << "]: "
                  << diagnostic.message << '\n';
    }
}

int compileSource(const std::string& filename, const Options& options,
                  const std::filesystem::path& executablePath) {
    std::ifstream input(filename, std::ios::binary);
    if (!input) {
        std::cerr << "swanc: cannot open '" << filename << "'\n";
        return 2;
    }
    const std::string source(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>()
    );

    swanc::CompilerOptions compilerOptions;
    compilerOptions.optimizationLevel = irOptimizationLevel(options.optimizationLevel);
    compilerOptions.moduleSearchPaths = options.moduleSearchPaths;
    // Release archives are relocatable: stdlib lives next to bin/swanc at
    // ../share/swan/stdlib. Keep explicit -I paths first, then try this path.
    if (!executablePath.empty()) {
        const auto& executable = executablePath;
        if (!executable.empty()) {
            compilerOptions.moduleSearchPaths.push_back(
                (executable.parent_path().parent_path() / "share" / "swan" / "stdlib").string()
            );
        }
    }
    swanc::Compiler compiler(compilerOptions);
    const auto compilation = compiler.compile(source, filename);
    printDiagnostics(filename, compilation);
    if (!compilation.ok()) return 1;

    if (options.mode == OutputMode::Check) {
        std::cout << filename << ": compiler pipeline OK ("
                  << compilation.statistics.tokenCount << " tokens, "
                  << compilation.statistics.topLevelStatementCount
                  << " top-level statements, "
                  << compilation.statistics.symbolCount << " symbols, "
                  << compilation.statistics.functionCount << " IR functions, "
                  << compilation.statistics.optimization.blocksRemoved
                  << " unreachable blocks removed, "
                  << compilation.statistics.optimization.instructionsRemoved
                  << " dead instructions removed)\n";
        return 0;
    }

    swanc::llvm_backend::LLVMModuleResult llvmModule;
    auto stage = swanc::llvm_backend::Generator::run(compilation.module, llvmModule);
    if (!stage.ready()) {
        for (const auto& diagnostic : stage.diagnostics)
            std::cerr << filename << ": error: [LLVM IR generation]: " << diagnostic << '\n';
        return 1;
    }
    stage = swanc::llvm_backend::Verifier::run(llvmModule);
    if (!stage.ready()) {
        for (const auto& diagnostic : stage.diagnostics)
            std::cerr << filename << ": error: [LLVM verification]: " << diagnostic << '\n';
        return 1;
    }
    if (!options.targetTriple.empty()) {
#if LLVM_VERSION_MAJOR >= 21
        llvmModule.module->setTargetTriple(llvm::Triple(options.targetTriple));
#else
        llvmModule.module->setTargetTriple(options.targetTriple);
#endif
    }
    stage = swanc::llvm_backend::Optimizer::run(
        llvmModule, options.optimizationLevel, options.cpu);
    if (!stage.ready()) {
        for (const auto& diagnostic : stage.diagnostics)
            std::cerr << filename << ": error: [LLVM optimization]: " << diagnostic << '\n';
        return 1;
    }

    const std::filesystem::path sourcePath(filename);
    const std::string base = sourcePath.stem().string();
    std::string outputPath = options.outputPath;
    if (outputPath.empty()) {
        if (options.mode == OutputMode::Object) outputPath = base + ".o";
        else if (options.mode == OutputMode::LLVMIR) outputPath = base + ".ll";
        else {
#ifdef _WIN32
            outputPath = base + ".exe";
#else
            outputPath = base;
#endif
        }
    }

    if (options.mode == OutputMode::LLVMIR) {
        stage = swanc::emitter::Emitter::run(llvmModule, outputPath);
        if (!stage.ready()) {
            for (const auto& diagnostic : stage.diagnostics)
                std::cerr << "swanc: error: [emission]: " << diagnostic << '\n';
            return 1;
        }
        std::cout << filename << ": emitted LLVM IR to " << outputPath << '\n';
        return 0;
    }

    swanc::llvm_backend::LLVMObjectResult object;
    stage = swanc::llvm_backend::TargetCodeGenerator::run(
        llvmModule, object, options.targetTriple, options.cpu,
        options.optimizationLevel
    );
    if (!stage.ready()) {
        for (const auto& diagnostic : stage.diagnostics)
            std::cerr << "swanc: error: [target code generation]: " << diagnostic << '\n';
        return 1;
    }

    if (options.mode == OutputMode::Object) {
        stage = swanc::emitter::Emitter::run(object, outputPath);
        if (!stage.ready()) {
            for (const auto& diagnostic : stage.diagnostics)
                std::cerr << "swanc: error: [object emission]: " << diagnostic << '\n';
            return 1;
        }
        std::cout << filename << ": emitted object file to " << outputPath << '\n';
        return 0;
    }

    const auto temporaryNonce =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path temporaryObject =
        std::filesystem::temp_directory_path() /
        (base + "." + std::to_string(temporaryNonce) + ".swan-link-input.o");
    stage = swanc::emitter::Emitter::run(object, temporaryObject.string());
    if (!stage.ready()) {
        for (const auto& diagnostic : stage.diagnostics)
            std::cerr << "swanc: error: [object emission]: " << diagnostic << '\n';
        return 1;
    }

    swanc::linker::LinkRequest request;
    // Do not bake the build machine's absolute compiler path into swanc.
    // Unix-like systems use their standard C++ driver; Windows uses clang++
    // from the separately installed LLVM distribution because link.exe does
    // not accept this driver's arguments.
#ifdef _WIN32
    bool useBundledWindowsDriver = false;
    request.driver = "clang++";
    if (!executablePath.empty()) {
        const auto bundledDriver = executablePath.parent_path() / "clang++.exe";
        std::error_code bundledDriverError;
        if (std::filesystem::is_regular_file(bundledDriver, bundledDriverError) &&
            !bundledDriverError) {
            request.driver = bundledDriver.string();
            useBundledWindowsDriver = true;
        }
    }
#else
    request.driver = "c++";
#endif
    if (const char* configured = std::getenv("SWAN_CXX")) {
        if (*configured) {
            request.driver = configured;
#ifdef _WIN32
            useBundledWindowsDriver = false;
#endif
        }
    } else if (const char* configured = std::getenv("CXX")) {
        if (*configured) {
            request.driver = configured;
#ifdef _WIN32
            useBundledWindowsDriver = false;
#endif
        }
    }
    request.outputPath = outputPath;
    request.objectFiles.push_back(temporaryObject.string());
    const std::string runtimeLibrary = findRuntimeLibrary(executablePath);
    if (runtimeLibrary.empty()) {
        std::cerr << "error: Swan runtime library was not found; set SWAN_RUNTIME_LIBRARY\n";
        return 1;
    }
    request.objectFiles.push_back(runtimeLibrary);
    const std::string uiRuntimeLibrary = findUiRuntimeLibrary(executablePath);
    if (uiRuntimeLibrary.empty()) {
        std::cerr << "error: SwanUI runtime library was not found; set SWAN_UI_RUNTIME_LIBRARY\\n";
        return 1;
    }
    request.objectFiles.push_back(uiRuntimeLibrary);
#ifndef _WIN32
    request.arguments.push_back("-pthread");
#else
    // The Windows LLVM SDK and Swan runtime are built with the static MSVC
    // CRT (/MT); keep generated executables on the same CRT to avoid mixing
    // allocator/runtime ownership across static-library boundaries.
    if (useBundledWindowsDriver) {
        request.arguments.push_back("-fuse-ld=lld");
        request.arguments.push_back("-B" + executablePath.parent_path().string());
    }
    request.arguments.push_back("-fms-runtime-lib=static");
#endif
    if (!options.targetTriple.empty())
        request.arguments.push_back("--target=" + options.targetTriple);
    swanc::linker::LinkResult linkResult;
    stage = swanc::linker::Linker::run(request, linkResult);
    std::error_code removeError;
    std::filesystem::remove(temporaryObject, removeError);
    if (!stage.ready()) {
        for (const auto& diagnostic : stage.diagnostics)
            std::cerr << "swanc: error: [linking]: " << diagnostic << '\n';
        return 1;
    }

    std::cout << filename << ": linked executable " << outputPath << '\n';
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    bool showHelp = false;
    bool showVersion = false;
    if (!parseOptions(argc, argv, options, showHelp, showVersion)) {
        printUsage(std::cerr);
        return 2;
    }
    if (showHelp) {
        printUsage(std::cout);
        return 0;
    }
    if (showVersion) {
        std::cout << "swanc " << SWAN_VERSION << '\n';
        return 0;
    }

    const auto executablePath = resolveExecutablePath(argv[0]);
    int result = 0;
    for (const auto& source : options.sources) {
        const int current = compileSource(source, options, executablePath);
        if (current == 2) result = 2;
        else if (current == 1 && result == 0) result = 1;
    }
    return result;
}
