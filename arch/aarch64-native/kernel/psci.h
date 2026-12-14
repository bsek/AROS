/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: PSCI calls, over the conduit the device tree's /psci node names.
*/

#ifndef KERNEL_PSCI_H
#define KERNEL_PSCI_H

#include <inttypes.h>

int psci_available(void);
int64_t psci_cpu_on(uint64_t mpidr, uint64_t entry);
void psci_system_reset(void);
void psci_system_off(void);

#endif /* KERNEL_PSCI_H */
