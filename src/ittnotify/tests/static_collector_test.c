/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35533: the collector sees the pre-init objects in creation order, and objects that the collector
 * appends to the static part lists are found by the static part after __itt_fini_ittlib.
 * Usage: static_collector_test <itt_test_collector library path> */

#include "itt_static_test.h"

typedef const char* (report_fn)(void);
typedef int (init_calls_fn)(void);

static void* collector_symbol(const char* name)
{
    if (ITT_TEST_GLOBAL.lib == NULL)
        return NULL;
    return (void*)(size_t)__itt_get_proc(ITT_TEST_GLOBAL.lib, name);
}

int main(int argc, char** argv)
{
    __itt_domain* d1;
    __itt_domain* d2;
    __itt_domain* post;
    __itt_domain* after;
    __itt_domain* tail;
    __itt_string_handle* s1;
    __itt_string_handle* s2;
    __itt_counter c1;
    __itt_counter c2;
    __itt_histogram* h1;
    unsigned long long tid = 7;
    __itt_context_metadata md[2];
    report_fn* report;
    init_calls_fn* init_calls;
    char expected[1024];

    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <collector library>\n", argv[0]);
        return 2;
    }
    itt_test_set_collector(argv[1]);

    d1 = __itt_domain_create("pre_domain_1");
    s1 = __itt_string_handle_create("pre_string_1");
    d2 = __itt_domain_create("pre_domain_2");
    s2 = __itt_string_handle_create("pre_string_2");
    c1 = __itt_counter_create("pre_counter", NULL);
    c2 = __itt_counter_create_typed("pre_counter", "pre_domain_1", __itt_metadata_u32);
    h1 = __itt_histogram_create(d2, "pre_histogram", __itt_metadata_u64, __itt_metadata_u64);
    md[0].type = __itt_context_tid;
    md[0].value = &tid;
    md[1].type = __itt_context_unitsA;
    md[1].value = (void*)"ms";
    __itt_bind_context_metadata_to_counter(c2, 2, md);
    CHECK((__itt_domain_create("pre_domain_1")) == d1 && (__itt_string_handle_create("pre_string_2")) == s2);
    CHECK(d1 && d2 && s1 && s2 && c1 && c2 && h1);

    /* Any regular ITT call loads the collector. */
    CHECK(__itt_get_collection_state() == __itt_collection_init_successful);
    report = (report_fn*)(size_t)collector_symbol("test_collector_report");
    init_calls = (init_calls_fn*)(size_t)collector_symbol("test_collector_init_calls");
    CHECK(report != NULL && init_calls != NULL);
    if (report == NULL || init_calls == NULL)
        return itt_test_result("static_collector_test");
    CHECK(init_calls() == 1);
    snprintf(expected, sizeof(expected),
             "D:pre_domain_1/(null)/0\n"
             "D:pre_domain_2/(null)/0\n"
             "S:pre_string_1/(null)/0\n"
             "S:pre_string_2/(null)/0\n"
             "C:pre_counter/(null)/%d\n"
             "C:pre_counter/pre_domain_1/%d\n"
             "H:pre_domain_2/pre_histogram/%d\n"
             "M:pre_counter/(null)/%d\n"
             "M:pre_counter/ms/%d\n",
             (int)__itt_metadata_u64, (int)__itt_metadata_u32, (int)__itt_metadata_u64,
             (int)__itt_context_tid, (int)__itt_context_unitsA);
    CHECK(strcmp(report(), expected) == 0);

    /* After init domain_create goes to the collector, which appends to the static part list. */
    post = __itt_domain_create("post_domain");
    CHECK(post != NULL && strcmp(post->nameA, "post_domain") == 0 && post->next == NULL);
    CHECK(d2->next == post);
    CHECK((__itt_domain_create("pre_domain_1")) == d1);
    /* The collector does not implement string handles. */
    CHECK((__itt_string_handle_create("pre_string_1")) == NULL);

    /* After fini the static part creates objects again and must see the collector's node. */
    itt_test_fini_ittlib();
    CHECK(ITT_TEST_GLOBAL.api_initialized == 0);
    CHECK((__itt_domain_create("post_domain")) == post);
    CHECK((__itt_domain_create("pre_domain_1")) == d1);
    CHECK((__itt_domain_create("pre_domain_2")) == d2);
    CHECK((__itt_string_handle_create("pre_string_1")) == s1);
    CHECK((__itt_counter_create_typed("pre_counter", "pre_domain_1", __itt_metadata_u32)) == c2);
    CHECK((__itt_histogram_create(d2, "pre_histogram", __itt_metadata_u64, __itt_metadata_u64)) == h1);
    after = __itt_domain_create("after_fini");
    CHECK(after != NULL && post->next == after);
    for (tail = ITT_TEST_GLOBAL.domain_list; tail->next != NULL; tail = tail->next) {}
    CHECK(tail == after);
    CHECK(itt_test_domain_count() == 4 && itt_test_string_count() == 2);
    CHECK(itt_test_counter_count() == 2 && itt_test_histogram_count() == 1 && itt_test_metadata_count() == 2);

    __itt_release_resources();
    return itt_test_result("static_collector_test");
}
