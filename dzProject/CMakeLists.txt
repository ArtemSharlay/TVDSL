cmake_minimum_required(VERSION 3.14)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
        "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project(dzProject)

include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.14.0
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# ---- Компилятор ----

add_executable(dzProject
    dzProject.cpp
    dzProject.h
    src/semantic_analyzer/semanticAnalyzer.cpp
    src/dfa/dfa.cpp
    src/parser/parser.cpp
    src/ir/IR.cpp
    src/jvm/JasminGenerator.cpp
)

target_include_directories(dzProject PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_definitions(dzProject PRIVATE
    CONFIG_PATH="${CMAKE_SOURCE_DIR}"
)

target_compile_features(dzProject PRIVATE cxx_std_20)

# ---- Тесты ----

enable_testing()

add_executable(FunnyTests
    tests/FunnyTests.cpp
)

# У FunnyTests собственный main(), поэтому gtest_main не нужен.
target_link_libraries(FunnyTests PRIVATE
    GTest::gtest
)

target_compile_features(FunnyTests PRIVATE cxx_std_20)

target_compile_definitions(FunnyTests PRIVATE
    FUNNY_COMPILER_EXE="$<TARGET_FILE:dzProject>"
    FUNNY_JASMIN_JAR="${CMAKE_SOURCE_DIR}/jasmin.jar"
    FUNNY_PROJECT_DIR="${CMAKE_SOURCE_DIR}"
)

add_dependencies(FunnyTests dzProject)

include(GoogleTest)

gtest_discover_tests(FunnyTests
    PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)