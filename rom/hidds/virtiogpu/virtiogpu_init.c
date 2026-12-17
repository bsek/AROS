/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: virtio-gpu Gfx Hidd initialization.
*/

#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/oop.h>

#include <aros/asmcall.h>
#include <aros/symbolsets.h>
#include <dos/dos.h>
#include <exec/tasks.h>
#include <graphics/driver.h>
#include <graphics/gfxbase.h>
#include <hidd/gfx.h>
#include <hidd/pci.h>
#include <oop/oop.h>
#include <utility/hooks.h>

#define DEBUG 0
#include <aros/debug.h>

#include "virtiogpu_intern.h"

#include LC_LIBDEFS_FILE

/* In the order of the attribute base macros in virtiogpu_intern.h */
static const STRPTR interfaces[ATTRBASES_NUM] =
{
    IID_Hidd_ChunkyBM,
    IID_Hidd_BitMap,
    IID_Hidd_Gfx,
    IID_Hidd_PixFmt,
    IID_Hidd_Sync,
    IID_Hidd,
    IID_Hidd_Display,
    IID_Hidd_DMEnum
};

struct VirtioGPUSearch
{
    OOP_AttrBase    pciDeviceAB;
    OOP_Object      *device;
};

AROS_UFH3(static void, VirtioGPU_Match,
    AROS_UFHA(struct Hook *, hook, A0),
    AROS_UFHA(OOP_Object *, device, A2),
    AROS_UFHA(APTR, unused, A1))
{
    AROS_USERFUNC_INIT

    struct VirtioGPUSearch *search = hook->h_Data;
    OOP_AttrBase HiddPCIDeviceAttrBase = search->pciDeviceAB;
    IPTR vendor = 0, product = 0;

    if (search->device)
        return;

    OOP_GetAttr(device, aHidd_PCIDevice_VendorID, &vendor);
    OOP_GetAttr(device, aHidd_PCIDevice_ProductID, &product);
    if (vendor == 0x1AF4 && product == VIRTIO_PCI_DEVICEID_GPU &&
        !HIDD_PCIDevice_Obtain(device, (STRPTR)"virtiogpu.hidd"))
        search->device = device;

    AROS_USERFUNC_EXIT
}

static OOP_Object *VirtioGPU_Find(void)
{
    OOP_Object *pci = OOP_NewObject(NULL, CLID_Hidd_PCI, NULL);
    struct VirtioGPUSearch search = { 0, NULL };
    struct Hook hook = { .h_Entry = (HOOKFUNC)VirtioGPU_Match, .h_Data = &search };

    if (!pci)
        return NULL;

    search.pciDeviceAB = OOP_ObtainAttrBase(IID_Hidd_PCIDevice);
    if (search.pciDeviceAB)
    {
        HIDD_PCI_EnumDevices(pci, &hook, NULL);
        OOP_ReleaseAttrBase(IID_Hidd_PCIDevice);
    }
    OOP_DisposeObject(pci);

    return search.device;
}

/* Sends the damage of the visible bitmap to the host */
static void VirtioGPU_FlushTask(struct VirtioGPUGfx_staticdata *xsd)
{
    for (;;)
    {
        struct VirtioGPUBitMapData *data = NULL;
        LONG x1, y1, x2, y2;
        ULONG res = 0, stride = 0;

        Wait(SIGBREAKF_CTRL_F);

        ObtainSemaphore(&xsd->lock);
        x1 = xsd->dx1; y1 = xsd->dy1;
        x2 = xsd->dx2; y2 = xsd->dy2;
        xsd->dx2 = xsd->dy2 = 0;
        xsd->dx1 = xsd->dy1 = 0x7FFFFFFF;
        if ((data = xsd->shown))
        {
            res = data->resource;
            stride = data->stride;

            /* Only what is on the scanout */
            if (x1 < data->scan_x) x1 = data->scan_x;
            if (y1 < data->scan_y) y1 = data->scan_y;
            if (x2 > data->scan_x + data->scan_w) x2 = data->scan_x + data->scan_w;
            if (y2 > data->scan_y + data->scan_h) y2 = data->scan_y + data->scan_h;
        }
        ReleaseSemaphore(&xsd->lock);

        if (res && x2 > x1 && y2 > y1)
            VirtioGPU_Flush(xsd->gpu, res, stride, x1, y1, x2 - x1, y2 - y1);
    }
}

static int VirtioGPUGfx_Init(LIBBASETYPEPTR LIBBASE)
{
    struct VirtioGPUGfx_staticdata *xsd = &LIBBASE->vsd;
    struct GfxBase *GfxBase;
    OOP_Object *pcidev;
    ULONG i;

    pcidev = VirtioGPU_Find();
    if (!pcidev)
        return FALSE;

    xsd->gpu = VirtioGPU_Open(OOPBase, pcidev);
    if (!xsd->gpu)
    {
        HIDD_PCIDevice_Release(pcidev);
        return FALSE;
    }

    for (i = 0; i < ATTRBASES_NUM; i++)
    {
        xsd->attrBases[i] = OOP_ObtainAttrBase(interfaces[i]);
        if (!xsd->attrBases[i])
            return FALSE;
    }
    xsd->basebm = OOP_FindClass(CLID_Hidd_BitMap);
    xsd->mid_Dispose = OOP_GetMethodID(IID_Root, moRoot_Dispose);
    InitSemaphore(&xsd->lock);
    xsd->dx1 = xsd->dy1 = 0x7FFFFFFF;

    xsd->flushtask = NewCreateTask(TASKTAG_NAME, "virtio-gpu flush",
                                   TASKTAG_PC, VirtioGPU_FlushTask,
                                   TASKTAG_PRI, 0,
                                   TASKTAG_ARG1, xsd,
                                   TAG_DONE);
    if (!xsd->flushtask)
        return FALSE;

    GfxBase = (struct GfxBase *)TaggedOpenLibrary(TAGGEDOPEN_GRAPHICS);
    if (!GfxBase)
        return FALSE;

    /* A native driver: it retires the firmware display in New() */
    i = AddDisplayDriver(xsd->gfxclass, NULL, TAG_DONE);
    D(bug("[VirtioGPU] AddDisplayDriver() result: %u\n", i));
    CloseLibrary(&GfxBase->LibNode);
    if (i)
        return FALSE;

    /* expunge protection */
    LIBBASE->library.lib_OpenCnt = 1;
    return TRUE;
}

ADD2INITLIB(VirtioGPUGfx_Init, 0)
