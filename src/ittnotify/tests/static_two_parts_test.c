/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35533: two libraries with their own static parts create the same names; each keeps its own objects.
 * Usage: static_two_parts_test <collector library path> */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#define ITT_TEST_IMPORT __declspec(dllimport)
#else
#define ITT_TEST_IMPORT
#endif

#define NAME_COUNT 5000

ITT_TEST_IMPORT void* part_a_string(const char* name);
ITT_TEST_IMPORT void* part_a_domain(const char* name);
ITT_TEST_IMPORT size_t part_a_string_count(void);
ITT_TEST_IMPORT void part_a_release(void);
ITT_TEST_IMPORT void* part_b_string(const char* name);
ITT_TEST_IMPORT void* part_b_domain(const char* name);
ITT_TEST_IMPORT size_t part_b_string_count(void);
ITT_TEST_IMPORT void part_b_release(void);

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void* a_strings[NAME_COUNT];
static void* b_strings[NAME_COUNT];

int main(int argc, char** argv)
{
    char name[64];
    int i;

    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <collector library>\n", argv[0]);
        return 2;
    }
#if defined(_WIN32)
    SetEnvironmentVariableA("INTEL_LIBITTNOTIFY64", argv[1]);
    SetEnvironmentVariableA("INTEL_LIBITTNOTIFY32", argv[1]);
#else
    setenv("INTEL_LIBITTNOTIFY64", argv[1], 1);
    setenv("INTEL_LIBITTNOTIFY32", argv[1], 1);
#endif

    for (i = 0; i < NAME_COUNT; i++)
    {
        snprintf(name, sizeof(name), "shared_%d", i);
        a_strings[i] = part_a_string(name);
        if (i % 2 == 0)
            b_strings[i] = part_b_string(name);
    }
    for (i = 0; i < NAME_COUNT; i++)
    {
        snprintf(name, sizeof(name), "shared_%d", i);
        if (i % 2 != 0)
            b_strings[i] = part_b_string(name);
        CHECK(a_strings[i] != NULL && b_strings[i] != NULL && a_strings[i] != b_strings[i]);
        CHECK(part_a_string(name) == a_strings[i]);
        CHECK(part_b_string(name) == b_strings[i]);
    }
    CHECK(part_a_string_count() == NAME_COUNT);
    CHECK(part_b_string_count() == NAME_COUNT);
    CHECK(part_a_domain("domain") != NULL && part_a_domain("domain") != part_b_domain("domain"));
    CHECK(part_b_domain("domain") == part_b_domain("domain"));

    part_a_release();
    CHECK(part_a_string_count() == 0 && part_b_string_count() == NAME_COUNT);
    CHECK(part_b_string("shared_1") == b_strings[1]);
    part_b_release();

    if (failures != 0)
    {
        fprintf(stderr, "static_two_parts_test: %d check(s) failed\n", failures);
        return 1;
    }
    printf("static_two_parts_test: passed\n");
    return 0;
}
