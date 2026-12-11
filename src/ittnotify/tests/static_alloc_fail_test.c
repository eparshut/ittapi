/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35533: when the index cannot be allocated the lookups fall back to the linear scan and stay correct.
 * Linked with -Wl,--wrap=malloc: allocations of at least fail_size bytes fail, list nodes are smaller.
 * Usage: static_alloc_fail_test <collector library path> */

#include "itt_static_test.h"

#define NAME_COUNT 1000

ITT_EXTERN_C void* __real_malloc(size_t size);
ITT_EXTERN_C void* __wrap_malloc(size_t size);

static volatile size_t fail_size = (size_t)-1;

ITT_EXTERN_C void* __wrap_malloc(size_t size)
{
    if (size >= fail_size)
        return NULL;
    return __real_malloc(size);
}

/* The index starts with 64 entries of two pointer-sized words. */
#define FIRST_INDEX_SIZE (64 * 2 * sizeof(void*))

static void check_names(const char* prefix, int count)
{
    static __itt_string_handle* handles[NAME_COUNT];
    static __itt_counter counters[NAME_COUNT];
    char name[64];
    __itt_string_handle* s;
    size_t base = itt_test_string_count();
    int i;

    for (i = 0; i < count; i++)
    {
        snprintf(name, sizeof(name), "%s_%d", prefix, i);
        handles[i] = __itt_string_handle_create(name);
        counters[i] = __itt_counter_create(name, prefix);
        CHECK(handles[i] != NULL && counters[i] != NULL);
    }
    for (i = 0; i < count; i++)
    {
        snprintf(name, sizeof(name), "%s_%d", prefix, i);
        CHECK((__itt_string_handle_create(name)) == handles[i]);
        CHECK((__itt_counter_create(name, prefix)) == counters[i]);
        CHECK((__itt_counter_create(name, NULL)) != counters[i]);
    }
    CHECK(itt_test_string_count() == base + (size_t)count);
    for (s = ITT_TEST_GLOBAL.string_list, i = 0; s != NULL && (size_t)i < base; s = s->next) i++;
    for (i = 0; s != NULL && i < count; s = s->next, i++)
        CHECK(s == handles[i]);
    CHECK(i == count && s == NULL);
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <collector library>\n", argv[0]);
        return 2;
    }
    itt_test_set_collector(argv[1]);

    /* No index at all. */
    fail_size = FIRST_INDEX_SIZE;
    check_names("no_index", NAME_COUNT);
    fail_size = (size_t)-1;
    check_names("no_index_after", 10);

    /* The index works again after the lists are freed. */
    __itt_release_resources();
    check_names("index", NAME_COUNT);

    /* The index fails to grow after it already holds entries. */
    __itt_release_resources();
    fail_size = FIRST_INDEX_SIZE * 4;
    check_names("grow_fail", NAME_COUNT);
    fail_size = (size_t)-1;
    check_names("grow_fail_after", 10);

    __itt_release_resources();
    return itt_test_result("static_alloc_fail_test");
}
