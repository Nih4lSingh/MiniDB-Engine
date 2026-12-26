cmake_minimum_required(VERSION 3.16)
project(MiniDB-Engine LANGUAGES CXX)

# Some MinGW libstdc++ builds lack the Windows Unicode print symbols.
# Check at link time before selecting the portable print path.
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_FLAGS "-std=c++23")
    check_cxx_source_compiles("#include <print>
int main() { std::print(\"hello\"); }" MINIDB_UNICODE_PRINT_LINKS)
    unset(CMAKE_REQUIRED_FLAGS)
    if(NOT MINIDB_UNICODE_PRINT_LINKS)
        set(MINIDB_PRINT_FALLBACK ON)
    endif()
endif()

add_library(minidb_core
    src/tokenizer.cpp
    src/parser.cpp
    src/database.cpp
    src/bplus_tree.cpp
)
target_include_directories(minidb_core PUBLIC include)
target_compile_features(minidb_core PUBLIC cxx_std_23)
if(MINIDB_PRINT_FALLBACK)
    target_compile_options(minidb_core PUBLIC -fexec-charset=ASCII)
endif()

add_executable(minidb src/main.cpp)
target_link_libraries(minidb PRIVATE minidb_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(minidb_tests tests/unit.cpp)
    target_link_libraries(minidb_tests PRIVATE minidb_core)
    add_test(NAME minidb_unit COMMAND minidb_tests)
    add_executable(storage_failures tests/storage_failures.cpp)
    target_link_libraries(storage_failures PRIVATE minidb_core)
    add_test(NAME storage_failures COMMAND storage_failures)
    set_tests_properties(storage_failures PROPERTIES FAIL_REGULAR_EXPRESSION "ghost")
    add_test(NAME minidb_cli_integration
        COMMAND ${CMAKE_COMMAND} -DMINIDB=$<TARGET_FILE:minidb>
            -DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/integration-data
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration.cmake)
endif()

add_executable(minidb_benchmark benchmarks/range_benchmark.cpp)
target_link_libraries(minidb_benchmark PRIVATE minidb_core)


add_executable(minidb_selectivity benchmarks/selectivity.cpp)
target_link_libraries(minidb_selectivity PRIVATE minidb_core)

if(WIN32)
    add_executable(minidb_storage benchmarks/storage.cpp)
    target_link_libraries(minidb_storage PRIVATE minidb_core psapi)
endif()
