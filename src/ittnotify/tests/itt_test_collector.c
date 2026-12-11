/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* Minimal collector for the static part tests. __itt_api_init records the objects spilled from the static
 * part lists, and the collector's domain_create appends to the static part list the way vtune-lite does. */

#include "ittnotify_config.h"
#include "ittnotify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if ITT_PLATFORM==ITT_PLATFORM_WIN
#define ITT_TEST_EXPORT __declspec(dllexport)
#define ITT_TEST_DOMAIN_CREATE "__itt_domain_createA"
#else
#define ITT_TEST_EXPORT __attribute__((visibility("default")))
#define ITT_TEST_DOMAIN_CREATE "__itt_domain_create"
#endif

static __itt_global* g_global = NULL;
static char g_report[1 << 16];
static size_t g_report_len = 0;
static int g_init_calls = 0;

static void report(const char* kind, const char* a, const char* b, int type)
{
    int n = snprintf(g_report + g_report_len, sizeof(g_report) - g_report_len, "%s:%s/%s/%d\n",
                     kind, a != NULL ? a : "(null)", b != NULL ? b : "(null)", type);
    if (n > 0 && (size_t)n < sizeof(g_report) - g_report_len)
        g_report_len += (size_t)n;
}

static __itt_domain* ITTAPI test_domain_create(const char* name)
{
    __itt_domain *h_tail = NULL, *h = NULL;

    if (name == NULL)
        return NULL;
    __itt_mutex_lock(&g_global->mutex);
    for (h = g_global->domain_list; h != NULL; h_tail = h, h = h->next)
    {
        if (h->nameA != NULL && !strcmp(h->nameA, name)) break;
    }
    if (h == NULL)
    {
        NEW_DOMAIN_A(g_global, h, h_tail, name);
    }
    __itt_mutex_unlock(&g_global->mutex);
    return h;
}

ITT_EXTERN_C ITT_TEST_EXPORT void ITTAPI __itt_api_init(__itt_global* p, __itt_group_id init_groups)
{
    __itt_domain* d;
    __itt_string_handle* s;
    __itt_counter_info_t* c;
    __itt_histogram* h;
    __itt_counter_metadata* m;
    int i;

    (void)init_groups;
    g_init_calls++;
    g_global = p;
    g_report_len = 0;
    g_report[0] = 0;
    for (d = p->domain_list; d != NULL; d = d->next)
        report("D", d->nameA, NULL, 0);
    for (s = p->string_list; s != NULL; s = s->next)
        report("S", s->strA, NULL, 0);
    for (c = p->counter_list; c != NULL; c = c->next)
        report("C", c->nameA, c->domainA, c->type);
    for (h = p->histogram_list; h != NULL; h = h->next)
        report("H", h->domain->nameA, h->nameA, (int)h->x_type);
    for (m = p->counter_metadata_list; m != NULL; m = m->next)
        report("M", ((__itt_counter_info_t*)m->counter)->nameA, m->str_valueA, (int)m->type);

    for (i = 0; p->api_list_ptr[i].name != NULL; i++)
    {
        if (!strcmp(p->api_list_ptr[i].name, ITT_TEST_DOMAIN_CREATE))
            *p->api_list_ptr[i].func_ptr = (void*)(size_t)test_domain_create;
    }
}

ITT_EXTERN_C ITT_TEST_EXPORT const char* test_collector_report(void)
{
    return g_report;
}

ITT_EXTERN_C ITT_TEST_EXPORT int test_collector_init_calls(void)
{
    return g_init_calls;
}
