/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35534: return values of the static part create stubs and of
 * __itt_get_collection_state() in every initialization state, including
 * concurrent first calls, calls racing with __itt_fini_ittlib() and the
 * lock-free no-collector paths. */

#define INTEL_ITTNOTIFY_API_PRIVATE
#include "ittnotify.h"
#include "ittnotify_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if ITT_PLATFORM!=ITT_PLATFORM_WIN
#include <sched.h>
#include <unistd.h>
#endif

#if ITT_PLATFORM==ITT_PLATFORM_WIN
#define MISSING_LIB "C:\\nonexistent_ittapi_dir\\libittnotify_missing.dll"
typedef HANDLE thread_t;
#else
#define MISSING_LIB "/nonexistent_ittapi_dir/libittnotify_missing.so"
typedef pthread_t thread_t;
#endif

#define THREADS 32
#define LIB_ENV "INTEL_LIBITTNOTIFY64"
#define GROUPS_ENV "INTEL_ITTNOTIFY_GROUPS"

extern __itt_global ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, _ittapi_global);
#define G ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, _ittapi_global)
ITT_EXTERN_C void ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, fini_ittlib)(void);
#define __itt_fini_ittlib ITT_JOIN(INTEL_ITTNOTIFY_PREFIX, fini_ittlib)

/* API macros expand to a bare ?: expression, so calls are parenthesized below. */
static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

static void set_env(const char* name, const char* value)
{
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    SetEnvironmentVariableA(name, value);
#else
    if (value != NULL)
        setenv(name, value, 1);
    else
        unsetenv(name);
#endif
}

/* Group variables (including the legacy aliases) would make init try to load a library. */
static void clear_group_env(void)
{
    set_env(GROUPS_ENV, NULL);
    set_env("KMP_FOR_TPROFILE", NULL);
    set_env("KMP_FOR_TCHECK", NULL);
}

static void test_yield(void)
{
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    SwitchToThread();
#else
    sched_yield();
#endif
}

/* The static dummy domain is zero-filled and shared by all names. */
static int is_dummy_domain(const __itt_domain* d)
{
    return d != NULL && d->flags == 0 && d->nameA == NULL && d->next == NULL;
}

static void check_null_args(void)
{
    CHECK((__itt_domain_create(NULL)) == NULL);
    CHECK((__itt_string_handle_create(NULL)) == NULL);
    CHECK((__itt_counter_create(NULL, "d")) == NULL);
    CHECK((__itt_counter_create_typed(NULL, "d", __itt_metadata_u64)) == NULL);
    CHECK((__itt_histogram_create(NULL, "h", __itt_metadata_u64, __itt_metadata_u64)) == NULL);
    CHECK((__itt_counter_create_v3(NULL, "c", __itt_metadata_u64)) == NULL);
}

/* Initialized and no collector is bound: stubs return their defaults
 * and the static part lists are not touched. */
static void check_initialized_defaults(void)
{
    static unsigned long long value = 1;
    __itt_context_metadata metadata;
    __itt_domain* d = (__itt_domain_create("test.domain"));
    __itt_counter_metadata* metadata_list = G.counter_metadata_list;

    CHECK(is_dummy_domain(d));
    CHECK(d == (__itt_domain_create("test.other")));
    CHECK((__itt_string_handle_create("test.string")) == NULL);
    CHECK((__itt_counter_create("test.counter", "test.domain")) == NULL);
    CHECK((__itt_counter_create_typed("test.counter", "test.domain", __itt_metadata_u64)) == NULL);
    CHECK((__itt_histogram_create(d, "test.histogram", __itt_metadata_u64, __itt_metadata_u64)) == NULL);
    CHECK((__itt_counter_create_v3(d, "test.counter", __itt_metadata_u64)) == NULL);
    metadata.type = __itt_context_tid;
    metadata.value = &value;
    __itt_bind_context_metadata_to_counter((__itt_counter)&value, 1, &metadata);
    CHECK(G.counter_metadata_list == metadata_list);
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    CHECK(d == (__itt_domain_createW(L"test.domain")));
    CHECK((__itt_string_handle_createW(L"test.string")) == NULL);
    CHECK((__itt_counter_createW(L"test.counter", L"test.domain")) == NULL);
    CHECK((__itt_counter_create_typedW(L"test.counter", L"test.domain", __itt_metadata_u64)) == NULL);
    CHECK((__itt_histogram_createW(d, L"test.histogram", __itt_metadata_u64, __itt_metadata_u64)) == NULL);
    CHECK((__itt_counter_createW_v3(d, L"test.counter", __itt_metadata_u64)) == NULL);
#endif
    check_null_args();
}

/* Not initialized and no library configured: stubs return NULL. */
static void check_uninitialized_no_collector(void)
{
    __itt_domain* d = (__itt_domain_create("test.domain"));
    CHECK(d == NULL);
    CHECK((__itt_string_handle_create("test.string")) == NULL);
    CHECK((__itt_counter_create("test.counter", "test.domain")) == NULL);
    CHECK((__itt_counter_create_typed("test.counter", "test.domain", __itt_metadata_u64)) == NULL);
    CHECK(G.domain_list == NULL);
    CHECK(G.string_list == NULL);
    CHECK(G.counter_list == NULL);
    check_null_args();
}

static int test_no_collector(void)
{
    set_env(LIB_ENV, NULL);
    clear_group_env();

    CHECK(G.state == __itt_collection_uninitialized);
    check_uninitialized_no_collector();
    CHECK(G.api_initialized == 0);
    CHECK(G.state == __itt_collection_collector_absent);

    CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);
    CHECK(G.api_initialized == 1);
    check_initialized_defaults();
    CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);

    __itt_fini_ittlib();
    CHECK(G.api_initialized == 0);
    check_uninitialized_no_collector();
    CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);
    check_initialized_defaults();

    __itt_release_resources();
    check_initialized_defaults();
    CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);
    return failures;
}

static int test_missing_lib(void)
{
    __itt_domain* d;
    __itt_string_handle* s;

    set_env(LIB_ENV, MISSING_LIB);
    clear_group_env();

    /* Before init the library is assumed to exist, so handles are kept in the lists. */
    d = (__itt_domain_create("test.pre"));
    s = (__itt_string_handle_create("test.pre"));
    CHECK(d != NULL && d->nameA != NULL && strcmp(d->nameA, "test.pre") == 0);
    CHECK(s != NULL && s->strA != NULL && strcmp(s->strA, "test.pre") == 0);
    CHECK(d == (__itt_domain_create("test.pre")));
    CHECK(G.state == __itt_collection_collector_exists);

    CHECK((__itt_get_collection_state()) == __itt_collection_init_fail);
    CHECK(G.domain_list == NULL);
    CHECK(G.string_list == NULL);
    check_initialized_defaults();

    __itt_fini_ittlib();
    CHECK((__itt_domain_create("test.domain")) == NULL);
    CHECK((__itt_string_handle_create("test.string")) == NULL);
    CHECK((__itt_get_collection_state()) == __itt_collection_init_fail);
    check_initialized_defaults();
    return failures;
}

typedef int (test_collector_get_t)(void);
typedef const char* (test_collector_name_t)(void);

static int test_collector(const char* path)
{
    __itt_domain* d;
    test_collector_get_t* calls;
    test_collector_name_t* domain_name;
    test_collector_name_t* string_name;

    set_env(LIB_ENV, path);
    clear_group_env();

    d = (__itt_domain_create("test.pre"));
    CHECK(d != NULL && strcmp(d->nameA, "test.pre") == 0);
    CHECK((__itt_string_handle_create("test.pre.string")) != NULL);

    CHECK((__itt_get_collection_state()) == __itt_collection_init_successful);
    CHECK(G.lib != NULL);
    if (G.lib == NULL)
        return failures + 1;
    calls = (test_collector_get_t*)(size_t)__itt_get_proc(G.lib, "test_collector_api_init_calls");
    domain_name = (test_collector_name_t*)(size_t)__itt_get_proc(G.lib, "test_collector_first_domain");
    string_name = (test_collector_name_t*)(size_t)__itt_get_proc(G.lib, "test_collector_first_string");
    CHECK(calls != NULL && domain_name != NULL && string_name != NULL);
    if (calls == NULL || domain_name == NULL || string_name == NULL)
        return failures + 1;

    /* __itt_api_init got the lists built before init, exactly once. */
    CHECK(calls() == 1);
    CHECK(strcmp(domain_name(), "test.pre") == 0);
    CHECK(strcmp(string_name(), "test.pre.string") == 0);
    CHECK(G.domain_list == d);

    /* The collector binds no create API, so the stubs keep their defaults. */
    CHECK(is_dummy_domain(__itt_domain_create("test.domain")));
    CHECK((__itt_string_handle_create("test.string")) == NULL);
    CHECK((__itt_get_collection_state()) == __itt_collection_init_successful);
    CHECK(calls() == 1);

    __itt_fini_ittlib();
    CHECK((__itt_domain_create("test.pre")) == d);
    CHECK((__itt_get_collection_state()) == __itt_collection_init_successful);
    CHECK(calls() == 2);
    return failures;
}

/* ---- threads ---- */

static volatile long start_flag = 0;
static volatile long stop_flag = 0;

static long load_flag(volatile long* p)
{
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    return InterlockedCompareExchange(p, 0, 0);
#else
    return __atomic_load_n(p, __ATOMIC_ACQUIRE);
#endif
}

static void store_flag(volatile long* p, long v)
{
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    InterlockedExchange(p, v);
#else
    __atomic_store_n(p, v, __ATOMIC_RELEASE);
#endif
}

static int thread_failures[THREADS + 1];

static void caller_iteration(int idx)
{
    __itt_domain* d = (__itt_domain_create("test.domain"));
    __itt_collection_state st = (__itt_get_collection_state());

    /* NULL before init, the shared dummy domain after it */
    if (d != NULL && !is_dummy_domain(d))
        thread_failures[idx]++;
    if ((__itt_string_handle_create("test.string")) != NULL)
        thread_failures[idx]++;
    if ((__itt_counter_create("test.counter", "test.domain")) != NULL)
        thread_failures[idx]++;
    if (st != __itt_collection_collector_absent)
        thread_failures[idx]++;
}

#if ITT_PLATFORM==ITT_PLATFORM_WIN
static DWORD WINAPI caller_thread(LPVOID arg)
#else
static void* caller_thread(void* arg)
#endif
{
    int idx = (int)(size_t)arg;
    int i;
    while (!load_flag(&start_flag))
        test_yield();
    for (i = 0; i < 2000 || (load_flag(&stop_flag) == 0 && i < 2000000); i++)
        caller_iteration(idx);
    return 0;
}

#if ITT_PLATFORM==ITT_PLATFORM_WIN
static DWORD WINAPI fini_thread(LPVOID arg)
#else
static void* fini_thread(void* arg)
#endif
{
    int i;
    (void)arg;
    while (!load_flag(&start_flag))
        test_yield();
    for (i = 0; i < 2000; i++)
    {
        __itt_fini_ittlib();
        if ((__itt_get_collection_state()) != __itt_collection_collector_absent)
            thread_failures[THREADS]++;
    }
    store_flag(&stop_flag, 1);
    return 0;
}

static int start_threads(thread_t* threads, int with_fini)
{
    int i;
    for (i = 0; i < THREADS; i++)
    {
        int is_fini = with_fini && i == THREADS - 1;
#if ITT_PLATFORM==ITT_PLATFORM_WIN
        threads[i] = CreateThread(NULL, 0, is_fini ? fini_thread : caller_thread, (LPVOID)(size_t)i, 0, NULL);
        if (threads[i] == NULL)
            break;
#else
        if (pthread_create(&threads[i], NULL, is_fini ? fini_thread : caller_thread, (void*)(size_t)i) != 0)
            break;
#endif
    }
    if (i < THREADS)
        store_flag(&stop_flag, 1);
    store_flag(&start_flag, 1);
    return i;
}

static void join_threads(thread_t* threads, int count)
{
    int i;
    for (i = 0; i < count; i++)
    {
#if ITT_PLATFORM==ITT_PLATFORM_WIN
        WaitForSingleObject(threads[i], INFINITE);
        CloseHandle(threads[i]);
#else
        pthread_join(threads[i], NULL);
#endif
    }
}

static int test_threads(int with_fini)
{
    thread_t threads[THREADS];
    int i;
    int started;

    set_env(LIB_ENV, NULL);
    clear_group_env();
    if (with_fini)
        CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);
    else
        store_flag(&stop_flag, 1);

    started = start_threads(threads, with_fini);
    CHECK(started == THREADS);
    join_threads(threads, started);

    for (i = 0; i <= THREADS; i++)
        CHECK(thread_failures[i] == 0);
    CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);
    check_initialized_defaults();
    return failures;
}

static volatile long fast_path_done = 0;

#if ITT_PLATFORM==ITT_PLATFORM_WIN
static DWORD WINAPI fast_path_thread(LPVOID arg)
#else
static void* fast_path_thread(void* arg)
#endif
{
    (void)arg;
    caller_iteration(0);
    store_flag(&fast_path_done, 1);
    return 0;
}

/* After init without a collector, create stubs and __itt_get_collection_state()
 * must not take the global mutex: they complete while another thread holds it. */
static int test_fast_path(void)
{
    thread_t thread;
    int i;

    set_env(LIB_ENV, NULL);
    clear_group_env();
    CHECK((__itt_get_collection_state()) == __itt_collection_collector_absent);

    __itt_mutex_lock(&G.mutex);
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    thread = CreateThread(NULL, 0, fast_path_thread, NULL, 0, NULL);
    if (thread == NULL)
#else
    if (pthread_create(&thread, NULL, fast_path_thread, NULL) != 0)
#endif
    {
        __itt_mutex_unlock(&G.mutex);
        CHECK(!"cannot create thread");
        return failures;
    }
    /* wait up to about 10 seconds */
    for (i = 0; i < 1000 && !load_flag(&fast_path_done); i++)
    {
#if ITT_PLATFORM==ITT_PLATFORM_WIN
        Sleep(10);
#else
        usleep(10000);
#endif
    }
    CHECK(load_flag(&fast_path_done) == 1);
    __itt_mutex_unlock(&G.mutex);
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
#else
    pthread_join(thread, NULL);
#endif
    CHECK(thread_failures[0] == 0);
    return failures;
}

int main(int argc, char** argv)
{
    int rc;
    const char* mode = argc > 1 ? argv[1] : "";

    if (strcmp(mode, "no_collector") == 0)
        rc = test_no_collector();
    else if (strcmp(mode, "missing_lib") == 0)
        rc = test_missing_lib();
    else if (strcmp(mode, "collector") == 0 && argc > 2)
        rc = test_collector(argv[2]);
    else if (strcmp(mode, "first_call_race") == 0)
        rc = test_threads(0);
    else if (strcmp(mode, "fini_race") == 0)
        rc = test_threads(1);
    else if (strcmp(mode, "fast_path") == 0)
        rc = test_fast_path();
    else
    {
        fprintf(stderr, "usage: %s no_collector|missing_lib|collector <lib>|first_call_race|fini_race|fast_path\n", argv[0]);
        return 2;
    }
    printf("%s: %s\n", mode, rc == 0 ? "PASSED" : "FAILED");
    return rc == 0 ? 0 : 1;
}
