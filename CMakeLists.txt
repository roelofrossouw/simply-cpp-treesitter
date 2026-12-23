cmake_minimum_required(VERSION 3.22)
set(SC_MODULE treesitter)
project(simply-cpp-${SC_MODULE} HOMEPAGE_URL "https://github.com/roelofrossouw/simply-cpp-treesitter" LANGUAGES C CXX)
include(cmake/sc_bootstrap.cmake)

option(SC_TREESITTER_BUILD_TESTS "Build simply-cpp-treesitter tests" ${PROJECT_IS_TOP_LEVEL})

get_sc_version()
message(STATUS "SimplyCPP ${SC_MODULE} Version: ${SC_VERSION}")

# sc-core only for the suite's build helpers and sc_test.h's conventions: the library itself needs nothing.
find_or_install_package(sc-core simply-cpp-dev simply-cpp 4.0.0)

# The versions vendored in third_party (both MIT, compiled in; see NOTICE).
set(SC_TREESITTER_TS_VERSION 0.27.3)
set(SC_TREESITTER_PHP_VERSION 0.25.2)

set(SOURCE_OBJECTS)
set(SOURCE_LIBRARIES)
set(SOURCE_LINK_LIBRARIES)

# tree-sitter's runtime (its lib.c amalgamation) and the PHP grammar, as C objects inside the module's libraries.
# Their symbols (ts_*, tree_sitter_php) are hidden from the shared library: a program that also links a
# tree-sitter of its own gets no clash.
add_library(sc-obj-treesitter-c OBJECT
        third_party/tree-sitter/src/lib.c
        third_party/tree-sitter-php/php/src/parser.c
        third_party/tree-sitter-php/php/src/scanner.c)
set_target_properties(sc-obj-treesitter-c PROPERTIES EXCLUDE_FROM_ALL ON C_STANDARD 11 C_VISIBILITY_PRESET hidden)
target_include_directories(sc-obj-treesitter-c PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter/include
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter/src
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter-php/php/src)
target_compile_definitions(sc-obj-treesitter-c PRIVATE TREE_SITTER_HIDE_SYMBOLS _POSIX_C_SOURCE=200112L _DEFAULT_SOURCE)
if (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(sc-obj-treesitter-c PRIVATE -w)
endif ()
list(APPEND SOURCE_OBJECTS $<TARGET_OBJECTS:sc-obj-treesitter-c>)

add_sc_object(treesitter INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/tree-sitter/include)
target_compile_definitions(sc-obj-treesitter PRIVATE TREE_SITTER_HIDE_SYMBOLS)
target_compile_definitions(sc-obj-treesitter PRIVATE
        SC_TREESITTER_VERSION="${SC_VERSION}"
        SC_TREESITTER_TS_VERSION="${SC_TREESITTER_TS_VERSION}"
        SC_TREESITTER_PHP_VERSION="${SC_TREESITTER_PHP_VERSION}")

add_sc_libraries(DESCRIPTION "simply-cpp syntax trees of source code (tree-sitter, PHP grammar)")
target_compile_features(sc-treesitter PUBLIC cxx_std_20)
target_compile_features(sc-treesitter-shared PUBLIC cxx_std_20)

install_sc_module(PATH_VARS CMAKE_INSTALL_INCLUDEDIR)
install(FILES cmake/SimplyCppFunctions.cmake cmake/sc_bootstrap.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/sc-treesitter
        COMPONENT development)

if (SC_TREESITTER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests sc-treesitter-test)
endif ()

package_sc_module(DEV_DEPENDS "simply-cpp-dev (>= 4.0.0~)")
