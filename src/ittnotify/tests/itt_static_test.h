/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* Helpers shared by the static part tests. */

#ifndef _ITT_STATIC_TEST_H_
#define _ITT_STATIC_TEST_H_

#include "ittnotify_config.h"
#include "ittnotify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if ITT_PLATFORM==ITT_PLATFORM_WIN
#include <windows.h>
#else
#include <pthread.h>
#endif

#if defined(__GNUC__) || defined(__clang__)
#define ITT_TEST_UNUSED __attribute__((unused))
#else
#define ITT_TEST_UNUSED
#endif

#define ITT_TEST_GLOBAL ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, _ittapi_global)
extern __itt_global ITT_TEST_GLOBAL;

ITT_EXTERN_C void ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, fini_ittlib)(void);
#define itt_test_fini_ittlib ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, fini_ittlib)

/* The API macros expand to a conditional expression, so calls inside CHECK comparisons are parenthesized. */
static int itt_test_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        itt_test_failures++; \
    } \
} while (0)

ITT_TEST_UNUSED static int itt_test_result(const char* name)
{
    if (itt_test_failures != 0)
    {
        fprintf(stderr, "%s: %d check(s) failed\n", name, itt_test_failures);
        return 1;
    }
    printf("%s: passed\n", name);
    return 0;
}

ITT_TEST_UNUSED static void itt_test_set_collector(const char* path)
{
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    SetEnvironmentVariableA("INTEL_LIBITTNOTIFY64", path);
    SetEnvironmentVariableA("INTEL_LIBITTNOTIFY32", path);
#else
    if (path != NULL)
    {
        setenv("INTEL_LIBITTNOTIFY64", path, 1);
        setenv("INTEL_LIBITTNOTIFY32", path, 1);
    }
    else
    {
        unsetenv("INTEL_LIBITTNOTIFY64");
        unsetenv("INTEL_LIBITTNOTIFY32");
    }
#endif
}

ITT_TEST_UNUSED static size_t itt_test_domain_count(void)
{
    size_t n = 0;
    __itt_domain* d;
    for (d = ITT_TEST_GLOBAL.domain_list; d != NULL; d = d->next) n++;
    return n;
}

ITT_TEST_UNUSED static size_t itt_test_string_count(void)
{
    size_t n = 0;
    __itt_string_handle* s;
    for (s = ITT_TEST_GLOBAL.string_list; s != NULL; s = s->next) n++;
    return n;
}

ITT_TEST_UNUSED static size_t itt_test_counter_count(void)
{
    size_t n = 0;
    __itt_counter_info_t* c;
    for (c = ITT_TEST_GLOBAL.counter_list; c != NULL; c = c->next) n++;
    return n;
}

ITT_TEST_UNUSED static size_t itt_test_histogram_count(void)
{
    size_t n = 0;
    __itt_histogram* h;
    for (h = ITT_TEST_GLOBAL.histogram_list; h != NULL; h = h->next) n++;
    return n;
}

ITT_TEST_UNUSED static size_t itt_test_metadata_count(void)
{
    size_t n = 0;
    __itt_counter_metadata* m;
    for (m = ITT_TEST_GLOBAL.counter_metadata_list; m != NULL; m = m->next) n++;
    return n;
}

#if ITT_PLATFORM==ITT_PLATFORM_WIN
typedef HANDLE itt_test_thread;
typedef DWORD (WINAPI *itt_test_thread_fn)(void*);
#define ITT_TEST_THREAD_FN(name) static DWORD WINAPI name(void* arg)
#define ITT_TEST_THREAD_RETURN return 0
ITT_TEST_UNUSED static int itt_test_thread_start(itt_test_thread* t, itt_test_thread_fn fn, void* arg)
{
    *t = CreateThread(NULL, 0, fn, arg, 0, NULL);
    return *t != NULL;
}
ITT_TEST_UNUSED static void itt_test_thread_join(itt_test_thread t)
{
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
}
#else
typedef pthread_t itt_test_thread;
typedef void* (*itt_test_thread_fn)(void*);
#define ITT_TEST_THREAD_FN(name) static void* name(void* arg)
#define ITT_TEST_THREAD_RETURN return NULL
ITT_TEST_UNUSED static int itt_test_thread_start(itt_test_thread* t, itt_test_thread_fn fn, void* arg)
{
    return pthread_create(t, NULL, fn, arg) == 0;
}
ITT_TEST_UNUSED static void itt_test_thread_join(itt_test_thread t)
{
    pthread_join(t, NULL);
}
#endif

#endif /* _ITT_STATIC_TEST_H_ */
