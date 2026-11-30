
cmake_minimum_required (VERSION 3.14)   
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project ("dz4")


include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)


set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)



add_executable (dz4 "dz4.cpp" "dz4.h" "src/semantic_analyzer/semanticAnalyzer.cpp" "src/dfa/dfa.cpp" "src/parser/parser.cpp" "src/ir/IR.cpp" )

target_include_directories(dz4 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_definitions(dz4 PRIVATE
    CONFIG_PATH="${CMAKE_SOURCE_DIR}"
)

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET dz4 PROPERTY CXX_STANDARD 20)
endif()

# ---- Тесты ----
enable_testing()

add_executable(optimize_tests "test/optimizeTest.cpp" "src/semantic_analyzer/semanticAnalyzer.cpp" "src/dfa/dfa.cpp" "src/parser/parser.cpp" "src/ir/IR.cpp")

target_include_directories(optimize_tests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_definitions(optimize_tests PRIVATE
    CONFIG_PATH="${CMAKE_SOURCE_DIR}"
)

set_property(TARGET optimize_tests PROPERTY CXX_STANDARD 20)


target_link_libraries(optimize_tests PRIVATE GTest::gtest_main)


include(GoogleTest)
gtest_discover_tests(optimize_tests)

add_test(NAME OptimizeTests COMMAND optimize_tests)