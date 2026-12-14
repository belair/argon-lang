cmake_minimum_required(VERSION 3.16)
project(Swan VERSION 1.0.0 LANGUAGES C CXX)

set(SWAN_VERSION "${PROJECT_VERSION}" CACHE STRING "Swan compiler version")

find_program(LLVM_CONFIG_EXECUTABLE NAMES llvm-config llvm-config-21 llvm-config-20 llvm-config-19 llvm-config-18 llvm-config-17 llvm-config-16 llvm-config-15 llvm-config-14)
if(LLVM_CONFIG_EXECUTABLE)
    execute_process(
        COMMAND ${LLVM_CONFIG_EXECUTABLE} --cmakedir
        OUTPUT_VARIABLE LLVM_CMAKE_DIR
        OUTPUT_STRIP_TRAILING_WHITESPACE
        RESULT_VARIABLE LLVM_CONFIG_RESULT
    )
    if(NOT LLVM_CONFIG_RESULT EQUAL 0)
        message(FATAL_ERROR "Could not locate LLVM CMake package using llvm-config.")
    endif()
    find_package(LLVM CONFIG REQUIRED PATHS "${LLVM_CMAKE_DIR}" NO_DEFAULT_PATH)
else()
    # Official Windows LLVM packages provide LLVMConfig.cmake but may omit
    # llvm-config. In that case let LLVM_DIR / CMAKE_PREFIX_PATH locate it.
    find_package(LLVM CONFIG REQUIRED)
endif()
add_definitions(${LLVM_DEFINITIONS})
# Swan release binaries dynamically link LLVM. Users install LLVM separately.
set(LLVM_LINK_LLVM_DYLIB ON)
llvm_map_components_to_libnames(SWAN_LLVM_LIBS Core Support Analysis Passes native)

# The compiler implementation is C++17. Use the host toolchain to build swanc;
# Swan source compilation will use LLVM APIs directly, not a compiler driver.

message(STATUS "Swan version: ${SWAN_VERSION}")
message(STATUS "Swan host C compiler: ${CMAKE_C_COMPILER}")
message(STATUS "Swan host C++ compiler: ${CMAKE_CXX_COMPILER}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
find_package(Threads REQUIRED)

enable_testing()

add_library(swan_runtime STATIC runtime/src/memory.cpp runtime/src/event_log.cpp runtime/src/runtime_context.cpp runtime/src/channel.cpp runtime/Runtime.cpp)
target_include_directories(swan_runtime PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/runtime/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
set_target_properties(swan_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(swan_runtime PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(swan_runtime PUBLIC Threads::Threads)
install(DIRECTORY runtime/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

add_library(swan_ui_runtime runtime/src/ui.cpp runtime/src/ui_animation.cpp)
target_include_directories(swan_ui_runtime PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/runtime/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_options(swan_ui_runtime PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(swan_ui_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(swan_ui_runtime PUBLIC swan_runtime)

add_executable(swan_ui_runtime_tests tests/runtime_ui_tests.cpp)
target_link_libraries(swan_ui_runtime_tests PRIVATE swan_ui_runtime)
target_compile_options(swan_ui_runtime_tests PRIVATE -UNDEBUG)
add_test(NAME swan_ui_runtime_tests COMMAND swan_ui_runtime_tests)

add_executable(swan_ui_animation_tests tests/runtime_ui_animation_tests.cpp)
target_link_libraries(swan_ui_animation_tests PRIVATE swan_ui_runtime)
target_compile_options(swan_ui_animation_tests PRIVATE -UNDEBUG)
add_test(NAME swan_ui_animation_tests COMMAND swan_ui_animation_tests)

add_executable(swan_runtime_memory_tests tests/runtime_memory_tests.cpp)
target_link_libraries(swan_runtime_memory_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_memory_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_memory_tests COMMAND swan_runtime_memory_tests)

add_executable(swan_runtime_api_tests tests/runtime_api_tests.cpp)
target_link_libraries(swan_runtime_api_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_api_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_api_tests COMMAND swan_runtime_api_tests)

add_executable(swan_runtime_event_log_tests tests/runtime_event_log_tests.cpp)
target_link_libraries(swan_runtime_event_log_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_event_log_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_event_log_tests COMMAND swan_runtime_event_log_tests)

add_executable(swan_runtime_context_tests tests/runtime_context_tests.cpp)
target_link_libraries(swan_runtime_context_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_context_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_context_tests COMMAND swan_runtime_context_tests)
set_tests_properties(swan_runtime_context_tests PROPERTIES TIMEOUT 30)

add_library(swanc_lexer
    src/Lexer.cpp
)
target_include_directories(swanc_lexer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_options(swanc_lexer PRIVATE -Wall -Wextra -Wpedantic)

add_library(swan_macro_expansion src/MacroExpansion.cpp)
target_include_directories(swan_macro_expansion PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swan_macro_expansion PUBLIC swanc_lexer)
target_compile_options(swan_macro_expansion PRIVATE -Wall -Wextra -Wpedantic)

add_library(swanc_parser src/Parser.cpp)
target_include_directories(swanc_parser PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swanc_parser PUBLIC swanc_lexer)
target_compile_options(swanc_parser PRIVATE -Wall -Wextra -Wpedantic)

add_library(swanc_semantic src/SemanticAnalyzer.cpp src/TraitResolution.cpp)
target_include_directories(swanc_semantic PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swanc_semantic PUBLIC swanc_parser)
target_compile_options(swanc_semantic PRIVATE -Wall -Wextra -Wpedantic)

add_library(swanc_ir
    src/IR.cpp
)

target_include_directories(swanc_ir PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(swanc_ir PUBLIC swanc_semantic)

target_compile_options(swanc_ir PRIVATE -Wall -Wextra -Wpedantic)

add_library(swanc_optimizer src/Optimizer.cpp)
target_include_directories(swanc_optimizer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swanc_optimizer PUBLIC swanc_ir)
target_compile_options(swanc_optimizer PRIVATE -Wall -Wextra -Wpedantic)

add_library(swanc_codegen src/CodeGenerator.cpp)
target_include_directories(swanc_codegen PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swanc_codegen PUBLIC swanc_optimizer)
target_compile_options(swanc_codegen PRIVATE -Wall -Wextra -Wpedantic)

add_executable(swanc_codegen_tests tests/codegen_tests.cpp)
target_link_libraries(swanc_codegen_tests PRIVATE swanc_codegen)
target_compile_options(swanc_codegen_tests PRIVATE -UNDEBUG)
target_compile_definitions(swanc_codegen_tests PRIVATE
    SWAN_COMPILER_PATH="${CMAKE_C_COMPILER}"
    SWAN_CXX_COMPILER_PATH="${CMAKE_CXX_COMPILER}"
    SWAN_RUNTIME_LIBRARY_PATH="$<TARGET_FILE:swan_runtime>"
    SWAN_RUNTIME_INCLUDE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/runtime/include"
)
add_dependencies(swanc_codegen_tests swan_runtime)
add_test(NAME swanc_codegen_tests COMMAND swanc_codegen_tests)

add_executable(swanc_ir_optimizer_tests tests/ir_optimizer_tests.cpp)
target_link_libraries(swanc_ir_optimizer_tests PRIVATE swanc_optimizer)
target_compile_options(swanc_ir_optimizer_tests PRIVATE -UNDEBUG)
add_test(NAME swanc_ir_optimizer_tests COMMAND swanc_ir_optimizer_tests)

add_library(swanc_compiler src/Compiler.cpp)
target_include_directories(swanc_compiler PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swanc_compiler PUBLIC swanc_optimizer swan_macro_expansion)
target_compile_options(swanc_compiler PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(swanc_compiler PRIVATE
    SWAN_STDLIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/stdlib"
    SWAN_INSTALL_STDLIB_DIR="${CMAKE_INSTALL_FULL_DATADIR}/swan/stdlib"
)

add_executable(swan-lex tools/swan-lex.cpp)
target_link_libraries(swan-lex PRIVATE swanc_lexer)
target_compile_definitions(swan-lex PRIVATE SWAN_VERSION="${SWAN_VERSION}")

add_executable(swanc tools/swanc.cpp)
target_link_libraries(swanc PRIVATE swanc_compiler)
target_compile_definitions(swanc PRIVATE SWAN_VERSION="${SWAN_VERSION}")
add_dependencies(swanc swan_runtime swan_ui_runtime)
target_compile_definitions(swanc PRIVATE
    SWAN_RUNTIME_LIBRARY_PATH="$<TARGET_FILE:swan_runtime>"
    SWAN_INSTALL_RUNTIME_LIBRARY_PATH="${CMAKE_INSTALL_FULL_LIBDIR}/${CMAKE_STATIC_LIBRARY_PREFIX}swan_runtime${CMAKE_STATIC_LIBRARY_SUFFIX}"
    SWAN_RUNTIME_LIBRARY_FILENAME="$<TARGET_FILE_NAME:swan_runtime>"
    SWAN_UI_RUNTIME_LIBRARY_PATH="$<TARGET_FILE:swan_ui_runtime>"
    SWAN_UI_RUNTIME_LIBRARY_FILENAME="$<TARGET_FILE_NAME:swan_ui_runtime>"
    SWAN_INSTALL_LIBDIR="${CMAKE_INSTALL_LIBDIR}"
)

add_executable(swanc_compiler_tests tests/compiler_tests.cpp)
target_link_libraries(swanc_compiler_tests PRIVATE swanc_compiler)
target_compile_options(swanc_compiler_tests PRIVATE -UNDEBUG)
target_compile_definitions(swanc_compiler_tests PRIVATE
    SWAN_TEST_STDLIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/stdlib"
)
add_test(NAME swanc_compiler_tests COMMAND swanc_compiler_tests)

add_executable(swanc_lexer_tests tests/lexer_tests.cpp)
target_link_libraries(swanc_lexer_tests PRIVATE swanc_lexer)
target_compile_options(swanc_lexer_tests PRIVATE -UNDEBUG)
add_test(NAME swanc_lexer_tests COMMAND swanc_lexer_tests)

add_executable(swanc_semantic_tests tests/semantic_tests.cpp)
target_link_libraries(swanc_semantic_tests PRIVATE swanc_semantic)
target_compile_options(swanc_semantic_tests PRIVATE -UNDEBUG)
add_test(NAME swanc_semantic_tests COMMAND swanc_semantic_tests)

add_executable(swanc_ir_tests tests/ir_tests.cpp)

target_link_libraries(swanc_ir_tests PRIVATE swanc_ir)

target_compile_options(swanc_ir_tests PRIVATE -UNDEBUG)

add_test(NAME swanc_ir_tests COMMAND swanc_ir_tests)

add_executable(swanc_parser_smoke tests/parser_smoke.cpp)
target_link_libraries(swanc_parser_smoke PRIVATE swanc_parser)
target_compile_options(swanc_parser_smoke PRIVATE -UNDEBUG)
add_test(NAME swanc_parser_smoke COMMAND swanc_parser_smoke)

# Exercise the actual command-line programs, not only their underlying libraries.
add_test(NAME swanc_valid_source
    COMMAND swanc ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.swan
)
add_test(NAME swanc_swanui_import
    COMMAND ${CMAKE_COMMAND}
        -DPROGRAM=$<TARGET_FILE:swanc>
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/swanui_smoke.swan
        -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/swanui_smoke_test
        -DSTDLIB=${CMAKE_CURRENT_SOURCE_DIR}/stdlib
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/swanui_smoke_test.cmake
)
add_test(NAME swanc_std_sort
    COMMAND ${CMAKE_COMMAND}
        -DPROGRAM=$<TARGET_FILE:swanc>
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/std_sort.swan
        -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/std_sort_test
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/std_sort_test.cmake
)
add_test(NAME swanc_multiple_sources
    COMMAND swanc
        ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.swan
        ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.swan
)
add_test(NAME swanc_invalid_source
    COMMAND ${CMAKE_COMMAND}
        -DPROGRAM=$<TARGET_FILE:swanc>
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/invalid.swan
        -DEXPECTED_EXIT=1
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.cmake
)
add_test(NAME swanc_missing_file
    COMMAND ${CMAKE_COMMAND}
        -DPROGRAM=$<TARGET_FILE:swanc>
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/does-not-exist.swan
        -DEXPECTED_EXIT=2
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.cmake
)
add_test(NAME swanc_rejects_c_emission
    COMMAND ${CMAKE_COMMAND}
        -DPROGRAM=$<TARGET_FILE:swanc>
        -DSOURCE=--emit-c
        -DEXPECTED_EXIT=2
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.cmake
)
add_test(NAME swanc_version COMMAND swanc --version)
set_tests_properties(swanc_version PROPERTIES PASS_REGULAR_EXPRESSION "swanc ${SWAN_VERSION}")
add_test(NAME swanc_help COMMAND swanc --help)
set_tests_properties(swanc_help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: swanc")
add_test(NAME swan_lex_version COMMAND swan-lex --version)
set_tests_properties(swan_lex_version PROPERTIES PASS_REGULAR_EXPRESSION "swan-lex ${SWAN_VERSION}")
add_test(NAME swan_lex_help COMMAND swan-lex --help)
set_tests_properties(swan_lex_help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: swan-lex")
add_test(NAME swan_lex_unknown_option
    COMMAND ${CMAKE_COMMAND}
        -DPROGRAM=$<TARGET_FILE:swan-lex>
        -DSOURCE=--unknown
        -DEXPECTED_EXIT=2
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.cmake
)


option(SWAN_ENABLE_FUZZING "Build the libFuzzer lexer and parser targets" OFF)
if(SWAN_ENABLE_FUZZING)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "SWAN_ENABLE_FUZZING requires Clang with libFuzzer support.")
    endif()

    target_compile_options(swanc_lexer PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)
    target_compile_options(swanc_parser PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)

    add_executable(swanc_lexer_fuzz tests/lexer_fuzz.cpp)
    target_link_libraries(swanc_lexer_fuzz PRIVATE swanc_lexer)
    target_compile_options(swanc_lexer_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
        -fno-omit-frame-pointer
        -Wall -Wextra -Wpedantic
    )
    target_link_options(swanc_lexer_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
    )

    add_executable(swanc_parser_fuzz tests/parser_fuzz.cpp)
    target_link_libraries(swanc_parser_fuzz PRIVATE swanc_parser swanc_lexer)
    target_compile_options(swanc_parser_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
        -fno-omit-frame-pointer
        -Wall -Wextra -Wpedantic
    )
    target_link_options(swanc_parser_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
    )
endif()

install(TARGETS swan_ui_runtime swanc_lexer swan_macro_expansion swanc_parser swanc_semantic swanc_ir swanc_optimizer swanc_codegen swanc_compiler swan_runtime swan-lex swanc
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY runtime/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY stdlib/ DESTINATION ${CMAKE_INSTALL_DATADIR}/swan/stdlib)
install(FILES LICENSE licenses/LLVM-LICENSE.txt DESTINATION .)
install(FILES README.md LEARNING_GUIDE.md docs/binary-releases.md runtime/README.md
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/swan
)

# Relocatable runtime lookup for extracted release archives.
if(APPLE)
    set_target_properties(swanc PROPERTIES INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
elseif(UNIX)
    set_target_properties(swanc PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
endif()

# SIL optimizer is independently buildable and testable.
add_library(swan_sil_optimizer
    src/SIL.cpp
    src/PipelineStage.cpp
)
target_include_directories(swan_sil_optimizer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_options(swan_sil_optimizer PRIVATE -Wall -Wextra -Wpedantic)

# Modular compiler pipeline stages. Each input-bearing API performs the corresponding
# lowering, analysis, verification, optimization, or backend operation.
add_library(swan_compiler_pipeline
    src/SourceManagerAndModuleResolver.cpp
    src/HIR.cpp
    src/THIR.cpp
    src/THIROptimizer.cpp
    src/MIR.cpp
    src/CMMSourcePipeline.cpp
    src/CMMAnalysis.cpp
    src/CMMStoragePlanner.cpp
    src/CMMOperations.cpp
    src/CMMVerifier.cpp
    src/Monomorphization.cpp
    src/LLVMIR.cpp
    src/LLVMBackend.cpp
    src/Linker.cpp
    src/Emitter.cpp
    src/PassManager.cpp
)
target_include_directories(swan_compiler_pipeline PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_include_directories(swan_compiler_pipeline SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
target_compile_options(swan_compiler_pipeline PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(swan_compiler_pipeline PRIVATE SWAN_HAS_LLVM=1)
target_link_libraries(swan_compiler_pipeline PUBLIC ${SWAN_LLVM_LIBS} swan_sil_optimizer swanc_ir)
target_link_libraries(swanc_compiler PUBLIC swan_compiler_pipeline)

add_executable(swan_llvm_ir_tests tests/llvm_ir_tests.cpp)
target_link_libraries(swan_llvm_ir_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_llvm_ir_tests PRIVATE -UNDEBUG)
add_test(NAME swan_llvm_ir_tests COMMAND swan_llvm_ir_tests)


add_executable(swan_macro_expansion_tests tests/macro_expansion_tests.cpp)
target_link_libraries(swan_macro_expansion_tests PRIVATE swan_macro_expansion swanc_parser)
target_compile_options(swan_macro_expansion_tests PRIVATE -UNDEBUG)
add_test(NAME swan_macro_expansion_tests COMMAND swan_macro_expansion_tests)

add_executable(swan_source_manager_tests tests/source_manager_tests.cpp)
target_link_libraries(swan_source_manager_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_source_manager_tests PRIVATE -UNDEBUG)
add_test(NAME swan_source_manager_tests COMMAND swan_source_manager_tests)

add_executable(swan_module_resolver_tests tests/module_resolver_tests.cpp)
target_link_libraries(swan_module_resolver_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_module_resolver_tests PRIVATE -UNDEBUG)
add_test(NAME swan_module_resolver_tests COMMAND swan_module_resolver_tests)

add_executable(swan_monomorphization_tests tests/monomorphization_tests.cpp)
target_link_libraries(swan_monomorphization_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_monomorphization_tests PRIVATE -UNDEBUG)
add_test(NAME swan_monomorphization_tests COMMAND swan_monomorphization_tests)

add_executable(swan_sil_optimizer_tests tests/sil_optimizer_tests.cpp)
target_link_libraries(swan_sil_optimizer_tests PRIVATE swan_sil_optimizer)
target_compile_options(swan_sil_optimizer_tests PRIVATE -UNDEBUG)
add_test(NAME swan_sil_optimizer_tests COMMAND swan_sil_optimizer_tests)

add_executable(swan_mir_tests tests/mir_tests.cpp)
target_link_libraries(swan_mir_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_mir_tests PRIVATE -UNDEBUG)
add_test(NAME swan_mir_tests COMMAND swan_mir_tests)

add_executable(swan_compiler_pipeline_tests tests/pipeline_skeleton_tests.cpp)
target_link_libraries(swan_compiler_pipeline_tests PRIVATE swan_compiler_pipeline swanc_semantic)
target_compile_options(swan_compiler_pipeline_tests PRIVATE -UNDEBUG)
add_test(NAME swan_compiler_pipeline_tests COMMAND swan_compiler_pipeline_tests)

install(TARGETS swan_sil_optimizer swan_compiler_pipeline
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)


option(SWAN_ENABLE_RUNTIME_SANITIZERS
    "Build the Swan runtime and its tests with AddressSanitizer and UndefinedBehaviorSanitizer"
    OFF
)
if(SWAN_ENABLE_RUNTIME_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "Runtime sanitizers require Clang or GCC.")
    endif()
    foreach(target swan_runtime swan_runtime_memory_tests swan_runtime_api_tests swan_runtime_event_log_tests swan_runtime_context_tests swan_ui_runtime swan_ui_runtime_tests swan_ui_animation_tests)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endforeach()
endif()
