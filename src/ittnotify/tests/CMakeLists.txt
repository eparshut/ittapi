#
# Copyright (C) 2026 Intel Corporation
# SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
#

find_package(Threads REQUIRED)

add_library(itt_static_test_collector SHARED test_collector.c)
target_include_directories(itt_static_test_collector PRIVATE
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/src/ittnotify)
if(WIN32)
    set_target_properties(itt_static_test_collector PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

add_executable(itt_static_part_test static_part_test.c)
target_include_directories(itt_static_part_test PRIVATE ${PROJECT_SOURCE_DIR}/src/ittnotify)
target_link_libraries(itt_static_part_test PRIVATE ittnotify Threads::Threads ${CMAKE_DL_LIBS})
add_dependencies(itt_static_part_test itt_static_test_collector)

foreach(mode no_collector missing_lib first_call_race fini_race fast_path)
    add_test(NAME static_part_${mode} COMMAND itt_static_part_test ${mode})
endforeach()
add_test(NAME static_part_collector
         COMMAND itt_static_part_test collector $<TARGET_FILE:itt_static_test_collector>)
set_tests_properties(static_part_no_collector static_part_missing_lib static_part_first_call_race
                     static_part_fini_race static_part_fast_path static_part_collector
                     PROPERTIES TIMEOUT 120)
