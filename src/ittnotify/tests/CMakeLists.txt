#
# Copyright (C) 2026 Intel Corporation
# SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
#

# Tests of the ITT API static part, enabled with -DITT_API_STATIC_TESTS=ON and run with ctest.

find_package(Threads REQUIRED)

set(ITT_STATIC_TEST_INCLUDES
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src/ittnotify)
set(ITT_STATIC_TEST_OUTPUT_DIR ${CMAKE_BINARY_DIR}/static_tests)

if(WIN32)
    set(ITT_STATIC_TEST_DEFS _CRT_SECURE_NO_WARNINGS)
endif()

function(itt_static_test_target target)
    target_include_directories(${target} PRIVATE ${ITT_STATIC_TEST_INCLUDES})
    target_compile_definitions(${target} PRIVATE ${ITT_STATIC_TEST_DEFS})
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${ITT_STATIC_TEST_OUTPUT_DIR}
        LIBRARY_OUTPUT_DIRECTORY ${ITT_STATIC_TEST_OUTPUT_DIR})
endfunction()

# Collector loaded by the tests through INTEL_LIBITTNOTIFY64/32.
add_library(itt_test_collector SHARED itt_test_collector.c)
itt_static_test_target(itt_test_collector)
target_link_libraries(itt_test_collector PRIVATE Threads::Threads)
set_target_properties(itt_test_collector PROPERTIES C_VISIBILITY_PRESET hidden)

function(itt_static_test name)
    add_executable(${name} ${name}.c)
    itt_static_test_target(${name})
    target_link_libraries(${name} PRIVATE ittnotify Threads::Threads ${CMAKE_DL_LIBS})
endfunction()

itt_static_test(static_index_test)
add_test(NAME static_index COMMAND static_index_test $<TARGET_FILE:itt_test_collector>)

itt_static_test(static_state_test)
add_test(NAME static_state_no_collector COMMAND static_state_test none)
add_test(NAME static_state_init_fail COMMAND static_state_test fail ${ITT_STATIC_TEST_OUTPUT_DIR}/no_such_collector)

itt_static_test(static_collector_test)
add_dependencies(static_collector_test itt_test_collector)
add_test(NAME static_collector COMMAND static_collector_test $<TARGET_FILE:itt_test_collector>)

# Two shared libraries, each with its own copy of the static part.
foreach(part a b)
    add_library(itt_test_part_${part} SHARED itt_test_part.c)
    itt_static_test_target(itt_test_part_${part})
    target_compile_definitions(itt_test_part_${part} PRIVATE ITT_TEST_PART=part_${part})
    set_target_properties(itt_test_part_${part} PROPERTIES C_VISIBILITY_PRESET hidden)
    target_link_libraries(itt_test_part_${part} PRIVATE ittnotify Threads::Threads ${CMAKE_DL_LIBS})
    if(NOT WIN32 AND NOT APPLE)
        # Keep the static part symbols local to each library.
        target_link_libraries(itt_test_part_${part} PRIVATE "-Wl,--exclude-libs,ALL")
    endif()
endforeach()
add_executable(static_two_parts_test static_two_parts_test.c)
itt_static_test_target(static_two_parts_test)
target_link_libraries(static_two_parts_test PRIVATE itt_test_part_a itt_test_part_b)
add_test(NAME static_two_parts COMMAND static_two_parts_test $<TARGET_FILE:itt_test_collector>)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    itt_static_test(static_alloc_fail_test)
    target_link_libraries(static_alloc_fail_test PRIVATE "-Wl,--wrap=malloc")
    add_test(NAME static_alloc_fail COMMAND static_alloc_fail_test $<TARGET_FILE:itt_test_collector>)
endif()
