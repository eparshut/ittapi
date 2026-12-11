/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* A shared library with its own copy of the static part, built twice as part_a and part_b. */

#include "itt_static_test.h"

#if ITT_PLATFORM==ITT_PLATFORM_WIN
#define ITT_TEST_EXPORT __declspec(dllexport)
#else
#define ITT_TEST_EXPORT __attribute__((visibility("default")))
#endif

#define ITT_TEST_PART_FN(name) ITT_JOIN(ITT_JOIN(ITT_TEST_PART, _), name)

ITT_EXTERN_C ITT_TEST_EXPORT void* ITT_TEST_PART_FN(string)(const char* name)
{
    return __itt_string_handle_create(name);
}

ITT_EXTERN_C ITT_TEST_EXPORT void* ITT_TEST_PART_FN(domain)(const char* name)
{
    return __itt_domain_create(name);
}

ITT_EXTERN_C ITT_TEST_EXPORT size_t ITT_TEST_PART_FN(string_count)(void)
{
    return itt_test_string_count();
}

ITT_EXTERN_C ITT_TEST_EXPORT void ITT_TEST_PART_FN(release)(void)
{
    __itt_release_resources();
}
