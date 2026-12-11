/*
  Copyright (C) 2026 Intel Corporation
  SPDX-License-Identifier: (BSD-3-Clause OR GPL-2.0-only)
*/

/* VASP-35534: minimal collector that records how often __itt_api_init is
 * called and which static part lists it receives. Binds no API pointers. */

#define INTEL_NO_MACRO_BODY
#define INTEL_ITTNOTIFY_API_PRIVATE
#include "ittnotify.h"
#include "ittnotify_config.h"

static int api_init_calls = 0;
static const char* first_domain = "";
static const char* first_string = "";

ITT_EXTERN_C void ITTAPI __itt_api_init(__itt_global* p, __itt_group_id init_groups)
{
    (void)init_groups;
    api_init_calls++;
    if (p != NULL && p->domain_list != NULL && p->domain_list->nameA != NULL)
        first_domain = p->domain_list->nameA;
    if (p != NULL && p->string_list != NULL && p->string_list->strA != NULL)
        first_string = p->string_list->strA;
}

ITT_EXTERN_C int test_collector_api_init_calls(void)
{
    return api_init_calls;
}

ITT_EXTERN_C const char* test_collector_first_domain(void)
{
    return first_domain;
}

ITT_EXTERN_C const char* test_collector_first_string(void)
{
    return first_string;
}
