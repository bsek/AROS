/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: An emulated CPU has no clock rate to report.
*/

#include <proto/exec.h>
#include <resources/processor.h>

#include "processor_intern.h"
#include "processor_arch_intern.h"

VOID ReadMaxFrequencyInformation(struct ARMProcessorInformation * info)
{
    info->MaxCPUFrequency = 0;
}

UQUAD GetCurrentProcessorFrequency(struct ProcessorBase *ProcessorBase, struct ARMProcessorInformation * info)
{
    return 0;
}
