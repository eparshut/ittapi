/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35533: create results without a collector and after a failed collector load.
 * Usage: static_state_test none | static_state_test fail <path that does not exist> */

#include "itt_static_test.h"

static void create_all(__itt_domain** d, __itt_string_handle** s, __itt_counter* c, __itt_histogram** h)
{
    __itt_domain fake_domain;

    memset(&fake_domain, 0, sizeof(fake_domain));
    *d = __itt_domain_create("state_domain");
    *s = __itt_string_handle_create("state_string");
    *c = __itt_counter_create_typed("state_counter", "state_domain", __itt_metadata_u64);
    *h = __itt_histogram_create(*d != NULL ? *d : &fake_domain, "state_histogram", __itt_metadata_u64, __itt_metadata_u64);
}

static void check_lists_empty(void)
{
    CHECK(ITT_TEST_GLOBAL.domain_list == NULL);
    CHECK(ITT_TEST_GLOBAL.string_list == NULL);
    CHECK(ITT_TEST_GLOBAL.counter_list == NULL);
    CHECK(ITT_TEST_GLOBAL.histogram_list == NULL);
    CHECK(ITT_TEST_GLOBAL.counter_metadata_list == NULL);
}

/* VASP-35533: without a collector the creates return NULL before init and a dummy domain after it. */
static void test_no_collector(void)
{
    __itt_domain* d;
    __itt_string_handle* s;
    __itt_counter c;
    __itt_histogram* h;

    itt_test_set_collector(NULL);
    create_all(&d, &s, &c, &h);
    CHECK(d == NULL && s == NULL && c == NULL && h == NULL);
    check_lists_empty();
    CHECK(ITT_TEST_GLOBAL.state == __itt_collection_collector_absent);

    CHECK(__itt_get_collection_state() == __itt_collection_collector_absent);
    CHECK(ITT_TEST_GLOBAL.api_initialized == 1);
    create_all(&d, &s, &c, &h);
    CHECK(d != NULL && d->nameA == NULL && d->next == NULL);
    CHECK((__itt_domain_create("other_domain")) == d);
    CHECK(s == NULL && c == NULL && h == NULL);
    check_lists_empty();
}

/* VASP-35533: a failed collector load frees the lists created before init; later creates stay empty. */
static void test_init_fail(const char* path)
{
    __itt_domain* d;
    __itt_string_handle* s;
    __itt_counter c;
    __itt_histogram* h;
    __itt_domain* dummy;

    itt_test_set_collector(path);
    create_all(&d, &s, &c, &h);
    CHECK(d != NULL && s != NULL && c != NULL && h != NULL);
    CHECK((__itt_domain_create("state_domain")) == d);
    CHECK((__itt_string_handle_create("state_string")) == s);
    CHECK(ITT_TEST_GLOBAL.state == __itt_collection_collector_exists);

    CHECK(__itt_get_collection_state() == __itt_collection_init_fail);
    check_lists_empty();
    create_all(&dummy, &s, &c, &h);
    CHECK(dummy != NULL && dummy->nameA == NULL);
    CHECK(s == NULL && c == NULL && h == NULL);
    check_lists_empty();

    itt_test_fini_ittlib();
    CHECK(ITT_TEST_GLOBAL.api_initialized == 0);
    create_all(&d, &s, &c, &h);
    CHECK(d == NULL && s == NULL && c == NULL && h == NULL);
    check_lists_empty();
}

int main(int argc, char** argv)
{
    if (argc >= 2 && strcmp(argv[1], "none") == 0)
        test_no_collector();
    else if (argc >= 3 && strcmp(argv[1], "fail") == 0)
        test_init_fail(argv[2]);
    else
    {
        fprintf(stderr, "usage: %s none | fail <missing library>\n", argv[0]);
        return 2;
    }
    return itt_test_result("static_state_test");
}
