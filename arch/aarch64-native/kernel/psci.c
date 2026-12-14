/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: PSCI calls, over the conduit the device tree's /psci node names.
*/

#include <aros/kernel.h>

#include "kernel_base.h"

#include <inttypes.h>

#include "kernel_intern.h"
#include "kernel_debug.h"

#include "psci.h"

#define PSCI_VERSION            0x84000000
#define PSCI_SYSTEM_OFF         0x84000008
#define PSCI_SYSTEM_RESET       0x84000009
#define PSCI_CPU_ON_AARCH64     0xC4000003

static int psci_smc = -1;       /* -1 not looked up, 0 hvc, 1 smc */

static int64_t psci_call(uint64_t fn, uint64_t a1, uint64_t a2, uint64_t a3)
{
    register uint64_t x0 asm("x0") = fn;
    register uint64_t x1 asm("x1") = a1;
    register uint64_t x2 asm("x2") = a2;
    register uint64_t x3 asm("x3") = a3;

    if (psci_smc)
        asm volatile("smc #0"
            : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3)
            :: "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12",
               "x13", "x14", "x15", "x16", "x17", "memory");
    else
        asm volatile("hvc #0"
            : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3)
            :: "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12",
               "x13", "x14", "x15", "x16", "x17", "memory");

    return (int64_t)x0;
}

/* VERSION first, so a missing EL3 monitor shows up as a log line */
int psci_available(void)
{
    void *node, *prop;
    const char *method;
    int64_t version;

    if (psci_smc >= 0)
        return 1;

    node = dt_find_node("/psci");
    prop = node ? dt_find_property(node, "method") : NULL;
    method = prop ? (const char *)dt_get_prop_value(prop) : NULL;

    if (!method)
        return 0;

    psci_smc = (method[0] == 's');

    version = psci_call(PSCI_VERSION, 0, 0, 0);
    bug("[Kernel] PSCI over %s, version %d.%d\n", method,
        (int)((version >> 16) & 0x7fff), (int)(version & 0xffff));

    if (version < 0)
    {
        psci_smc = -1;
        return 0;
    }

    return 1;
}

int64_t psci_cpu_on(uint64_t mpidr, uint64_t entry)
{
    return psci_call(PSCI_CPU_ON_AARCH64, mpidr, entry, 0);
}

/* Both return only if there is no PSCI or the call failed */
void psci_system_reset(void)
{
    if (psci_available())
        psci_call(PSCI_SYSTEM_RESET, 0, 0, 0);
}

void psci_system_off(void)
{
    if (psci_available())
        psci_call(PSCI_SYSTEM_OFF, 0, 0, 0);
}
