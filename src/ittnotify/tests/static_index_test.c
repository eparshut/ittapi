/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35533: object lookup in the static part before the collector is loaded (hash index over the lists).
 * Usage: static_index_test <collector library path>. The collector is never loaded here: create calls do not
 * initialize the library, they only fill the lists. */

#include "itt_static_test.h"

#define NAME_COUNT 20000
#define THREAD_COUNT 32
#define THREAD_SHARED_NAMES 200
#define THREAD_OWN_NAMES 100

/* Pairs of names with the same 32-bit FNV-1a hash. */
static const char* collisions[][2] = {
    { "costarring", "liquid" },
    { "declinate",  "macallums" },
    { "altarage",   "zinke" },
    { "altarages",  "zinkes" }
};
#define COLLISION_COUNT (sizeof(collisions) / sizeof(collisions[0]))

static unsigned int fnv1a(const char* s)
{
    unsigned int h = 2166136261u;
    for (; *s; s++)
    {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}

static void make_name(char* buf, size_t size, const char* prefix, int i)
{
    snprintf(buf, size, "%s_%d", prefix, i);
}

/* VASP-35533: many string handles, re-creation returns the same pointer and the list keeps creation order. */
static void test_string_handles(void)
{
    static __itt_string_handle* handles[NAME_COUNT];
    char name[64];
    __itt_string_handle* s;
    size_t base = itt_test_string_count();
    int i;

    for (i = 0; i < NAME_COUNT; i++)
    {
        make_name(name, sizeof(name), "string", i);
        handles[i] = __itt_string_handle_create(name);
        CHECK(handles[i] != NULL);
        CHECK(handles[i] != NULL && strcmp(handles[i]->strA, name) == 0);
    }
    for (i = NAME_COUNT - 1; i >= 0; i--)
    {
        make_name(name, sizeof(name), "string", i);
        CHECK((__itt_string_handle_create(name)) == handles[i]);
    }
    CHECK(itt_test_string_count() == base + NAME_COUNT);

    /* The list is in creation order and NULL terminated. */
    for (s = ITT_TEST_GLOBAL.string_list, i = 0; s != NULL && (size_t)i < base; s = s->next) i++;
    for (i = 0; s != NULL && i < NAME_COUNT; s = s->next, i++)
        CHECK(s == handles[i]);
    CHECK(i == NAME_COUNT && s == NULL);

    CHECK((__itt_string_handle_create(NULL)) == NULL);
    CHECK((__itt_string_handle_create("")) != NULL);
    CHECK((__itt_string_handle_create("")) == (__itt_string_handle_create("")));
}

/* VASP-35533: names with equal hashes stay distinct objects in every list. */
static void test_hash_collisions(void)
{
    size_t i;
    __itt_domain* d = __itt_domain_create("collision_domain");

    for (i = 0; i < COLLISION_COUNT; i++)
    {
        const char* a = collisions[i][0];
        const char* b = collisions[i][1];
        __itt_string_handle* sa;
        __itt_string_handle* sb;
        __itt_domain* da;
        __itt_domain* db;
        __itt_counter ca;
        __itt_counter cb;
        __itt_histogram* ha;
        __itt_histogram* hb;

        CHECK(fnv1a(a) == fnv1a(b));

        sa = __itt_string_handle_create(a);
        sb = __itt_string_handle_create(b);
        CHECK(sa != NULL && sb != NULL && sa != sb);
        CHECK((__itt_string_handle_create(a)) == sa);
        CHECK((__itt_string_handle_create(b)) == sb);

        da = __itt_domain_create(a);
        db = __itt_domain_create(b);
        CHECK(da != NULL && db != NULL && da != db);
        CHECK((__itt_domain_create(a)) == da);
        CHECK((__itt_domain_create(b)) == db);

        ca = __itt_counter_create(a, "collision");
        cb = __itt_counter_create(b, "collision");
        CHECK(ca != NULL && cb != NULL && ca != cb);
        CHECK((__itt_counter_create(a, "collision")) == ca);
        CHECK((__itt_counter_create(b, "collision")) == cb);

        ha = __itt_histogram_create(d, a, __itt_metadata_u64, __itt_metadata_u64);
        hb = __itt_histogram_create(d, b, __itt_metadata_u64, __itt_metadata_u64);
        CHECK(ha != NULL && hb != NULL && ha != hb);
        CHECK((__itt_histogram_create(d, a, __itt_metadata_u64, __itt_metadata_u64)) == ha);
        CHECK((__itt_histogram_create(d, b, __itt_metadata_u64, __itt_metadata_u64)) == hb);
    }
}

/* VASP-35533: domains, and the list order of a mixed sequence of new and repeated names. */
static void test_domains(void)
{
    static __itt_domain* domains[NAME_COUNT];
    char name[64];
    __itt_domain* d;
    size_t base = itt_test_domain_count();
    int i;

    for (i = 0; i < NAME_COUNT; i++)
    {
        make_name(name, sizeof(name), "domain", i);
        domains[i] = __itt_domain_create(name);
        CHECK(domains[i] != NULL && domains[i]->flags == 1 && strcmp(domains[i]->nameA, name) == 0);
        if (i > 0)
        {
            make_name(name, sizeof(name), "domain", i / 2);
            CHECK((__itt_domain_create(name)) == domains[i / 2]);
        }
    }
    CHECK(itt_test_domain_count() == base + NAME_COUNT);
    for (d = ITT_TEST_GLOBAL.domain_list, i = 0; d != NULL && (size_t)i < base; d = d->next) i++;
    for (i = 0; d != NULL && i < NAME_COUNT; d = d->next, i++)
        CHECK(d == domains[i]);
    CHECK(i == NAME_COUNT && d == NULL);
    CHECK((__itt_domain_create(NULL)) == NULL);
}

/* VASP-35533: counters match on name, domain name (both NULL or equal) and type. */
static void test_counters(void)
{
    __itt_domain* d1 = __itt_domain_create("counter_domain_1");
    __itt_domain* d2 = __itt_domain_create("counter_domain_2");
    __itt_counter c_null, c_d1, c_d2, c_d1_u32, c_null_u32, c_v3_d1, c_v3_d2_s64;
    __itt_counter_info_t* info;
    size_t base = itt_test_counter_count();

    c_null = __itt_counter_create("counter", NULL);
    c_d1 = __itt_counter_create("counter", "counter_domain_1");
    c_d2 = __itt_counter_create("counter", "counter_domain_2");
    c_d1_u32 = __itt_counter_create_typed("counter", "counter_domain_1", __itt_metadata_u32);
    c_null_u32 = __itt_counter_create_typed("counter", NULL, __itt_metadata_u32);
    CHECK(c_null != NULL && c_d1 != NULL && c_d2 != NULL && c_d1_u32 != NULL && c_null_u32 != NULL);
    CHECK(c_null != c_d1 && c_null != c_d2 && c_d1 != c_d2 && c_d1 != c_d1_u32 && c_null != c_null_u32);
    CHECK(c_d1_u32 != c_null_u32);
    CHECK(itt_test_counter_count() == base + 5);

    /* __itt_counter_create uses the u64 type. */
    CHECK((__itt_counter_create_typed("counter", NULL, __itt_metadata_u64)) == c_null);
    CHECK((__itt_counter_create_typed("counter", "counter_domain_1", __itt_metadata_u64)) == c_d1);
    CHECK((__itt_counter_create("counter", NULL)) == c_null);
    CHECK((__itt_counter_create("counter", "counter_domain_2")) == c_d2);

    /* The v3 variant matches on the domain name. */
    c_v3_d1 = __itt_counter_create_v3(d1, "counter", __itt_metadata_u64);
    CHECK(c_v3_d1 == c_d1);
    CHECK((__itt_counter_create_v3(d1, "counter", __itt_metadata_u32)) == c_d1_u32);
    c_v3_d2_s64 = __itt_counter_create_v3(d2, "counter", __itt_metadata_s64);
    CHECK(c_v3_d2_s64 != NULL && c_v3_d2_s64 != c_d2);
    CHECK((__itt_counter_create_typed("counter", "counter_domain_2", __itt_metadata_s64)) == c_v3_d2_s64);
    CHECK((__itt_counter_create_v3(NULL, "counter", __itt_metadata_u64)) == NULL);
    CHECK((__itt_counter_create_v3(d1, NULL, __itt_metadata_u64)) == NULL);
    CHECK((__itt_counter_create(NULL, "counter_domain_1")) == NULL);

    /* An empty domain name is not a NULL domain. */
    CHECK((__itt_counter_create("counter", "")) != c_null);
    CHECK((__itt_counter_create("counter", "")) == (__itt_counter_create("counter", "")));
    CHECK(itt_test_counter_count() == base + 7);

    info = (__itt_counter_info_t*)c_d1_u32;
    CHECK(strcmp(info->nameA, "counter") == 0 && strcmp(info->domainA, "counter_domain_1") == 0);
    CHECK(info->type == (int)__itt_metadata_u32);
    info = (__itt_counter_info_t*)c_null;
    CHECK(info->domainA == NULL && info->type == (int)__itt_metadata_u64);
}

/* VASP-35533: histograms match on the domain pointer and the name. */
static void test_histograms(void)
{
    __itt_domain* d1 = __itt_domain_create("histogram_domain_1");
    __itt_domain* d2 = __itt_domain_create("histogram_domain_2");
    __itt_histogram* h1;
    __itt_histogram* h2;
    size_t base = itt_test_histogram_count();

    h1 = __itt_histogram_create(d1, "histogram", __itt_metadata_u64, __itt_metadata_u64);
    h2 = __itt_histogram_create(d2, "histogram", __itt_metadata_u64, __itt_metadata_u64);
    CHECK(h1 != NULL && h2 != NULL && h1 != h2);
    CHECK(h1->domain == d1 && h2->domain == d2);
    /* The axis types are not part of the key. */
    CHECK((__itt_histogram_create(d1, "histogram", __itt_metadata_u32, __itt_metadata_double)) == h1);
    CHECK(h1->x_type == __itt_metadata_u64);
    CHECK((__itt_histogram_create(d2, "histogram", __itt_metadata_u64, __itt_metadata_u64)) == h2);
    CHECK((__itt_histogram_create(NULL, "histogram", __itt_metadata_u64, __itt_metadata_u64)) == NULL);
    CHECK((__itt_histogram_create(d1, NULL, __itt_metadata_u64, __itt_metadata_u64)) == NULL);
    CHECK(itt_test_histogram_count() == base + 2);
}

/* VASP-35533: counter metadata matches on the counter and the metadata type. */
static void test_counter_metadata(void)
{
    __itt_counter c1 = __itt_counter_create("metadata_counter_1", NULL);
    __itt_counter c2 = __itt_counter_create("metadata_counter_2", NULL);
    unsigned long long tid = 42, tid2 = 43;
    __itt_context_metadata md[3];
    __itt_context_metadata md2[1];
    __itt_counter_metadata* m;
    size_t base = itt_test_metadata_count();

    md[0].type = __itt_context_nameA;
    md[0].value = (void*)"metadata name";
    md[1].type = __itt_context_tid;
    md[1].value = &tid;
    md[2].type = __itt_context_unknown;
    md[2].value = &tid;
    __itt_bind_context_metadata_to_counter(c1, 3, md);
    CHECK(itt_test_metadata_count() == base + 2);

    /* Binding the same types again adds nothing and keeps the first values. */
    md2[0].type = __itt_context_tid;
    md2[0].value = &tid2;
    __itt_bind_context_metadata_to_counter(c1, 1, md2);
    __itt_bind_context_metadata_to_counter(c1, 3, md);
    CHECK(itt_test_metadata_count() == base + 2);

    __itt_bind_context_metadata_to_counter(c2, 1, md2);
    CHECK(itt_test_metadata_count() == base + 3);

    for (m = ITT_TEST_GLOBAL.counter_metadata_list; m != NULL; m = m->next)
    {
        if (m->counter == c1 && m->type == __itt_context_tid)
            CHECK(m->value == 42);
        if (m->counter == c2 && m->type == __itt_context_tid)
            CHECK(m->value == 43);
        if (m->counter == c1 && m->type == __itt_context_nameA)
            CHECK(strcmp(m->str_valueA, "metadata name") == 0);
    }
}

#if ITT_PLATFORM==ITT_PLATFORM_WIN
/* VASP-35533: W variants use their own index; A and W objects with the same name are distinct. */
static void test_wide(void)
{
    __itt_domain* dw = __itt_domain_createW(L"wide_domain");
    __itt_domain* da = __itt_domain_createA("wide_domain");
    __itt_string_handle* sw = __itt_string_handle_createW(L"wide_string");
    __itt_string_handle* sa = __itt_string_handle_createA("wide_string");
    __itt_counter cw, cw_typed, cw_v3, ca;
    __itt_histogram* hw;
    __itt_histogram* ha;
    size_t i;

    CHECK(dw != NULL && da != NULL && dw != da);
    CHECK((__itt_domain_createW(L"wide_domain")) == dw);
    CHECK((__itt_domain_createA("wide_domain")) == da);
    CHECK(sw != NULL && sa != NULL && sw != sa);
    CHECK((__itt_string_handle_createW(L"wide_string")) == sw);
    CHECK((__itt_string_handle_createA("wide_string")) == sa);
    CHECK((__itt_domain_createW(NULL)) == NULL);
    CHECK((__itt_string_handle_createW(NULL)) == NULL);

    cw = __itt_counter_createW(L"wide_counter", L"wide_domain");
    ca = __itt_counter_createA("wide_counter", "wide_domain");
    CHECK(cw != NULL && ca != NULL && cw != ca);
    CHECK((__itt_counter_createW(L"wide_counter", L"wide_domain")) == cw);
    CHECK((__itt_counter_createW(L"wide_counter", NULL)) != cw);
    cw_typed = __itt_counter_create_typedW(L"wide_counter", L"wide_domain", __itt_metadata_u64);
    CHECK(cw_typed == cw);
    cw_v3 = __itt_counter_createW_v3(dw, L"wide_counter", __itt_metadata_u64);
    CHECK(cw_v3 == cw);
    /* An A domain has no W name, so it matches the W counter without a domain. */
    CHECK((__itt_counter_createW_v3(da, L"wide_counter", __itt_metadata_u64)) == (__itt_counter_createW(L"wide_counter", NULL)));

    hw = __itt_histogram_createW(dw, L"wide_histogram", __itt_metadata_u64, __itt_metadata_u64);
    ha = __itt_histogram_createA(dw, "wide_histogram", __itt_metadata_u64, __itt_metadata_u64);
    CHECK(hw != NULL && ha != NULL && hw != ha);
    CHECK((__itt_histogram_createW(dw, L"wide_histogram", __itt_metadata_u64, __itt_metadata_u64)) == hw);
    CHECK((__itt_histogram_createW(da, L"wide_histogram", __itt_metadata_u64, __itt_metadata_u64)) != hw);

    for (i = 0; i < 2000; i++)
    {
        wchar_t wname[64];
        __itt_string_handle* h;
        _snwprintf_s(wname, 64, _TRUNCATE, L"wide_%u", (unsigned)i);
        h = __itt_string_handle_createW(wname);
        CHECK(h != NULL && wcscmp(h->strW, wname) == 0);
        CHECK((__itt_string_handle_createW(wname)) == h);
    }
}
#endif /* ITT_PLATFORM==ITT_PLATFORM_WIN */

/* VASP-35533: nodes appended to the lists by someone else (as vtune-lite and PTI do) are found by later lookups. */
static void test_external_append(void)
{
    __itt_domain* first = __itt_domain_create("external_dup");
    __itt_domain* tail;
    __itt_domain* h = NULL;
    __itt_domain* dup = NULL;
    __itt_string_handle* stail;
    __itt_string_handle* sh = NULL;
    size_t count;

    for (tail = ITT_TEST_GLOBAL.domain_list; tail->next != NULL; tail = tail->next) {}
    NEW_DOMAIN_A(&ITT_TEST_GLOBAL, h, tail, "external_domain");
    CHECK(h != NULL);
    tail = h;
    /* A duplicate appended after the original: the first node wins, as with the linear scan. */
    NEW_DOMAIN_A(&ITT_TEST_GLOBAL, dup, tail, "external_dup");
    CHECK(dup != NULL);
    count = itt_test_domain_count();

    CHECK((__itt_domain_create("external_domain")) == h);
    CHECK((__itt_domain_create("external_dup")) == first);
    CHECK(itt_test_domain_count() == count);

    for (stail = ITT_TEST_GLOBAL.string_list; stail->next != NULL; stail = stail->next) {}
    NEW_STRING_HANDLE_A(&ITT_TEST_GLOBAL, sh, stail, "external_string");
    CHECK(sh != NULL);
    CHECK((__itt_string_handle_create("external_string")) == sh);

    /* A new node created after the external ones goes to the real tail. */
    h = __itt_domain_create("after_external");
    CHECK(h != NULL && dup->next == h && h->next == NULL);
}

/* VASP-35533: a collector that drops the list head (VTune does this for an empty first domain) makes the index rebuild. */
static void test_head_change(void)
{
    __itt_domain* old_head = ITT_TEST_GLOBAL.domain_list;
    __itt_domain* second = old_head->next;
    const char* old_name = old_head->nameA;
    __itt_domain* again;
    __itt_domain* d;

    ITT_TEST_GLOBAL.domain_list = second;
    CHECK((__itt_domain_create(second->nameA)) == second);
    again = __itt_domain_create(old_name);
    CHECK(again != NULL && again != old_head && strcmp(again->nameA, old_name) == 0);
    for (d = ITT_TEST_GLOBAL.domain_list; d->next != NULL; d = d->next) {}
    CHECK(d == again);
    CHECK((__itt_domain_create(old_name)) == again);

    /* Restore the old head so that __itt_release_resources frees it. */
    old_head->next = ITT_TEST_GLOBAL.domain_list;
    ITT_TEST_GLOBAL.domain_list = old_head;
    CHECK((__itt_domain_create(old_name)) == old_head);
}

typedef struct
{
    int id;
    __itt_string_handle* shared[THREAD_SHARED_NAMES];
    __itt_domain* own[THREAD_OWN_NAMES];
} thread_data;

ITT_TEST_THREAD_FN(thread_body)
{
    thread_data* data = (thread_data*)arg;
    char name[64];
    int i;

    for (i = 0; i < THREAD_SHARED_NAMES; i++)
    {
        make_name(name, sizeof(name), "thread_shared", (i + data->id * 7) % THREAD_SHARED_NAMES);
        data->shared[(i + data->id * 7) % THREAD_SHARED_NAMES] = __itt_string_handle_create(name);
    }
    for (i = 0; i < THREAD_OWN_NAMES; i++)
    {
        snprintf(name, sizeof(name), "thread_%d_own_%d", data->id, i);
        data->own[i] = __itt_domain_create(name);
    }
    ITT_TEST_THREAD_RETURN;
}

/* VASP-35533: concurrent creates of the same and of different names. */
static void test_threads(void)
{
    static thread_data data[THREAD_COUNT];
    itt_test_thread threads[THREAD_COUNT];
    size_t strings = itt_test_string_count();
    size_t domains = itt_test_domain_count();
    char name[64];
    int i, j, started = 0;

    for (i = 0; i < THREAD_COUNT; i++)
    {
        data[i].id = i;
        if (itt_test_thread_start(&threads[i], thread_body, &data[i]))
            started++;
        else
            break;
    }
    CHECK(started == THREAD_COUNT);
    for (i = 0; i < started; i++)
        itt_test_thread_join(threads[i]);

    for (j = 0; j < THREAD_SHARED_NAMES; j++)
    {
        make_name(name, sizeof(name), "thread_shared", j);
        CHECK(data[0].shared[j] != NULL);
        CHECK((__itt_string_handle_create(name)) == data[0].shared[j]);
        for (i = 1; i < started; i++)
            CHECK(data[i].shared[j] == data[0].shared[j]);
    }
    for (i = 0; i < started; i++)
    {
        for (j = 0; j < THREAD_OWN_NAMES; j++)
        {
            snprintf(name, sizeof(name), "thread_%d_own_%d", i, j);
            CHECK(data[i].own[j] != NULL && (__itt_domain_create(name)) == data[i].own[j]);
        }
    }
    CHECK(itt_test_string_count() == strings + THREAD_SHARED_NAMES);
    CHECK(itt_test_domain_count() == domains + (size_t)started * THREAD_OWN_NAMES);
}

/* VASP-35533: __itt_release_resources frees the lists together with the index; later creates start over. */
static void test_release_resources(void)
{
    __itt_domain* d;
    __itt_string_handle* s;
    __itt_counter c;
    __itt_histogram* h;
    unsigned long long tid = 1;
    __itt_context_metadata md;

    __itt_release_resources();
    CHECK(ITT_TEST_GLOBAL.domain_list == NULL && ITT_TEST_GLOBAL.string_list == NULL);
    CHECK(ITT_TEST_GLOBAL.counter_list == NULL && ITT_TEST_GLOBAL.histogram_list == NULL);
    CHECK(ITT_TEST_GLOBAL.counter_metadata_list == NULL);

    d = __itt_domain_create("domain_1");
    s = __itt_string_handle_create("string_1");
    c = __itt_counter_create("counter", NULL);
    h = __itt_histogram_create(d, "histogram", __itt_metadata_u64, __itt_metadata_u64);
    md.type = __itt_context_tid;
    md.value = &tid;
    __itt_bind_context_metadata_to_counter(c, 1, &md);
    CHECK(d != NULL && ITT_TEST_GLOBAL.domain_list == d && d->next == NULL);
    CHECK(s != NULL && ITT_TEST_GLOBAL.string_list == s && s->next == NULL);
    CHECK(c != NULL && ITT_TEST_GLOBAL.counter_list == (__itt_counter_info_t*)c);
    CHECK(h != NULL && ITT_TEST_GLOBAL.histogram_list == h);
    CHECK(itt_test_metadata_count() == 1);
    CHECK((__itt_domain_create("domain_1")) == d);
    CHECK((__itt_string_handle_create("string_1")) == s);
    CHECK((__itt_counter_create("counter", NULL)) == c);
    CHECK((__itt_histogram_create(d, "histogram", __itt_metadata_u64, __itt_metadata_u64)) == h);
    __itt_bind_context_metadata_to_counter(c, 1, &md);
    CHECK(itt_test_metadata_count() == 1);
    CHECK(itt_test_domain_count() == 1 && itt_test_string_count() == 1);

    __itt_release_resources();
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <collector library>\n", argv[0]);
        return 2;
    }
    itt_test_set_collector(argv[1]);

    test_string_handles();
    test_hash_collisions();
    test_domains();
    test_counters();
    test_histograms();
    test_counter_metadata();
#if ITT_PLATFORM==ITT_PLATFORM_WIN
    test_wide();
#endif
    test_external_append();
    test_head_change();
    test_threads();
    CHECK(ITT_TEST_GLOBAL.api_initialized == 0);
    CHECK(ITT_TEST_GLOBAL.state == __itt_collection_collector_exists);
    test_release_resources();
    return itt_test_result("static_index_test");
}
