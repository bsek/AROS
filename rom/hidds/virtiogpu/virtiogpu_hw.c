/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: virtio-gpu control queue, over virtio.device's PCI transport.
*/

/* As virtio.device builds it */
#define __OOP_NOLIBBASE__
#define __OOP_NOMETHODBASES__

#define DEBUG 0
#include <aros/debug.h>

#include <proto/exec.h>
#include <proto/oop.h>
#include <exec/interrupts.h>
#include <hidd/pci.h>
#include <string.h>

#include "virtio_hw.c"
#include "virtio_queue.c"

#include "virtiogpu_hw.h"

#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error virtio-gpu structures are little endian
#endif

#define VGPU_QUEUE_SIZE 16
#define VGPU_RESP_OFF   2048    /* Command and response share one page */

struct VirtioGPU
{
    struct VirtIOBase       vb;
    __typeof__(*(device_t)0) devdata;
    device_t                dev;
    struct virtio_queue     *ctrlq;
    struct virtio_queue     *cursorq;
    UBYTE                   *buf;
    UQUAD                   bufbus;
    struct SignalSemaphore  lock;
    struct Interrupt        irq;
    struct Task * volatile  waiter;
    volatile ULONG          waitmask;
    ULONG                   nextres;
    ULONG                   prefw, prefh;

    /* Cursor queue entries are sent without waiting for them */
    struct SignalSemaphore  curlock;
    struct virtio_gpu_update_cursor *curcmd;
    UQUAD                   curcmdbus;
    ULONG                   *curimage;
    ULONG                   curres;
    ULONG                   curhotx, curhoty;
    LONG                    curx, cury;     /* Last position */
    BOOL                    curvisible;
};

#define VGPU_CURSOR_BYTES   (VIRTIO_GPU_CURSOR_SIZE * VIRTIO_GPU_CURSOR_SIZE * 4)

static AROS_INTH1(VirtioGPU_IRQ, struct VirtioGPU *, gpu)
{
    AROS_INTFUNC_INIT

    struct Task *waiter;

    /* Reading the ISR acknowledges it */
    (void)*gpu->dev->dev_ISR;

    waiter = gpu->waiter;
    if (waiter)
        Signal(waiter, gpu->waitmask);

    return FALSE;

    AROS_INTFUNC_EXIT
}

/* Send the command in buf and wait for its answer. Caller holds the lock. */
static BOOL VirtioGPU_Command(struct VirtioGPU *gpu, ULONG cmdlen,
                              ULONG resplen, ULONG resptype)
{
    struct virtio_queue *q = gpu->ctrlq;
    struct virtio_gpu_ctrl_hdr *resp = (APTR)(gpu->buf + VGPU_RESP_OFF);
    UWORD idx = q->q_Avail->idx;
    BYTE sig = AllocSignal(-1);

    memset(resp, 0, resplen);

    q->q_Desc[0].addr  = gpu->bufbus;
    q->q_Desc[0].len   = cmdlen;
    q->q_Desc[0].flags = VIRTQ_DESC_F_NEXT;
    q->q_Desc[0].next  = 1;
    q->q_Desc[1].addr  = gpu->bufbus + VGPU_RESP_OFF;
    q->q_Desc[1].len   = resplen;
    q->q_Desc[1].flags = VIRTQ_DESC_F_WRITE;
    q->q_Desc[1].next  = 0;
    q->q_Avail->ring[idx % q->q_Size] = 0;

    if (sig >= 0)
    {
        SetSignal(0, 1UL << sig);
        gpu->waitmask = 1UL << sig;
        gpu->waiter = FindTask(NULL);
    }

    __sync_synchronize();
    q->q_Avail->idx = idx + 1;
    __sync_synchronize();
    *q->q_Notify = q->q_Index;

    /* Without a signal to spare, poll */
    while (q->q_Used->idx != (UWORD)(idx + 1))
    {
        if (sig >= 0)
            Wait(1UL << sig);
    }
    __sync_synchronize();

    if (sig >= 0)
    {
        gpu->waiter = NULL;
        SetSignal(0, 1UL << sig);
        FreeSignal(sig);
    }

    if (resp->type != resptype)
    {
        D(bug("[VirtioGPU] command %x answered %x\n",
              ((struct virtio_gpu_ctrl_hdr *)gpu->buf)->type, resp->type));
        return FALSE;
    }
    return TRUE;
}

static APTR VirtioGPU_Request(struct VirtioGPU *gpu, ULONG type, ULONG len)
{
    struct virtio_gpu_ctrl_hdr *hdr = (APTR)gpu->buf;

    memset(hdr, 0, len);
    hdr->type = type;
    return hdr;
}

static BOOL VirtioGPU_Simple(struct VirtioGPU *gpu, ULONG len)
{
    return VirtioGPU_Command(gpu, len, sizeof(struct virtio_gpu_ctrl_hdr),
                             VIRTIO_GPU_RESP_OK_NODATA);
}

static void VirtioGPU_QueryDisplay(struct VirtioGPU *gpu)
{
    struct virtio_gpu_resp_display_info *info =
        (APTR)(gpu->buf + VGPU_RESP_OFF);

    VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_GET_DISPLAY_INFO,
                      sizeof(struct virtio_gpu_ctrl_hdr));
    if (VirtioGPU_Command(gpu, sizeof(struct virtio_gpu_ctrl_hdr),
                          sizeof(*info), VIRTIO_GPU_RESP_OK_DISPLAY_INFO) &&
        info->pmodes[0].enabled)
    {
        gpu->prefw = info->pmodes[0].r.width;
        gpu->prefh = info->pmodes[0].r.height;
    }
    D(bug("[VirtioGPU] preferred mode %ux%u\n", gpu->prefw, gpu->prefh));
}

struct VirtioGPU *VirtioGPU_Open(struct Library *oopbase, OOP_Object *pcidev)
{
    struct VirtioGPU *gpu = AllocMem(sizeof(*gpu), MEMF_CLEAR | MEMF_PUBLIC);
    struct VirtIOBase *VirtIOBase;
    device_t dev;
    struct TagItem attrs[] =
    {
        { 0, TRUE },
        { 0, TRUE },
        { TAG_DONE, 0 }
    };

    if (!gpu)
        return NULL;

    VirtIOBase = &gpu->vb;
    dev = gpu->dev = &gpu->devdata;
    InitSemaphore(&gpu->lock);
    InitSemaphore(&gpu->curlock);

    VirtIOBase->virtio_OOPBase = oopbase;
    VirtIOBase->virtio_HiddPCIDeviceAttrBase = OOP_ObtainAttrBase(IID_Hidd_PCIDevice);
    VirtIOBase->virtio_HiddPCIDeviceMethodBase = OOP_GetMethodID(IID_Hidd_PCIDevice, 0);
    VirtIOBase->virtio_HiddPCIDriverMethodBase = OOP_GetMethodID(IID_Hidd_PCIDriver, 0);
    if (!VirtIOBase->virtio_HiddPCIDeviceAttrBase)
        goto fail;

    dev->dev_VirtIOBase = VirtIOBase;
    dev->dev_Object = pcidev;
    OOP_GetAttr(pcidev, aHidd_PCIDevice_Driver, (IPTR *)&dev->dev_PCIDriverObject);

    attrs[0].ti_Tag = aHidd_PCIDevice_isMEM;
    attrs[1].ti_Tag = aHidd_PCIDevice_isMaster;
    OOP_SetAttrs(pcidev, attrs);

    if (!virtio_hw_map(dev) || !virtio_hw_reset(dev) ||
        !virtio_hw_negotiate_features(dev, (UQUAD)1 << VIRTIO_F_VERSION_1))
        goto fail;

    gpu->ctrlq = virtio_alloc_queue(dev, 0, VGPU_QUEUE_SIZE);
    if (!gpu->ctrlq || !virtio_hw_setup_queue(dev, 0, gpu->ctrlq))
        goto fail;

    gpu->buf = HIDD_PCIDriver_AllocPCIMem(dev->dev_PCIDriverObject, 4096);
    if (!gpu->buf)
        goto fail;
    gpu->bufbus = (UQUAD)(IPTR)HIDD_PCIDriver_CPUtoPCI(dev->dev_PCIDriverObject, gpu->buf);

    /* Without a cursor the base class draws one */
    gpu->cursorq = virtio_alloc_queue(dev, 1, VGPU_QUEUE_SIZE);
    if (gpu->cursorq && virtio_hw_setup_queue(dev, 1, gpu->cursorq))
    {
        gpu->curcmd = HIDD_PCIDriver_AllocPCIMem(dev->dev_PCIDriverObject,
                                                 VGPU_QUEUE_SIZE * sizeof(*gpu->curcmd));
        gpu->curimage = HIDD_PCIDriver_AllocPCIMem(dev->dev_PCIDriverObject, VGPU_CURSOR_BYTES);
    }
    if (gpu->curcmd && gpu->curimage)
        gpu->curcmdbus = (UQUAD)(IPTR)HIDD_PCIDriver_CPUtoPCI(dev->dev_PCIDriverObject, gpu->curcmd);
    else
    {
        if (gpu->curcmd)
            HIDD_PCIDriver_FreePCIMem(dev->dev_PCIDriverObject, gpu->curcmd);
        if (gpu->curimage)
            HIDD_PCIDriver_FreePCIMem(dev->dev_PCIDriverObject, gpu->curimage);
        gpu->curcmd = NULL;
        gpu->curimage = NULL;
    }

    gpu->irq.is_Node.ln_Type = NT_INTERRUPT;
    gpu->irq.is_Node.ln_Name = "virtio-gpu";
    gpu->irq.is_Code = (VOID_FUNC)VirtioGPU_IRQ;
    gpu->irq.is_Data = gpu;
    if (!HIDD_PCIDriver_AddInterrupt(dev->dev_PCIDriverObject, pcidev, &gpu->irq))
        goto fail;

    if (!virtio_hw_driver_ok(dev))
        goto fail;

    gpu->nextres = 1;
    gpu->prefw = 1024;
    gpu->prefh = 768;
    ObtainSemaphore(&gpu->lock);
    VirtioGPU_QueryDisplay(gpu);
    ReleaseSemaphore(&gpu->lock);

    return gpu;

fail:
    /* Leave it reset, so nothing it was given stays in use */
    D(bug("[VirtioGPU] device setup failed\n"));
    if (dev->dev_CommonCfg)
        virtio_hw_stop(dev);
    if (gpu->irq.is_Code)
        HIDD_PCIDriver_RemoveInterrupt(dev->dev_PCIDriverObject, pcidev, &gpu->irq);
    if (gpu->buf)
        HIDD_PCIDriver_FreePCIMem(dev->dev_PCIDriverObject, gpu->buf);
    if (gpu->curcmd)
        HIDD_PCIDriver_FreePCIMem(dev->dev_PCIDriverObject, gpu->curcmd);
    if (gpu->curimage)
        HIDD_PCIDriver_FreePCIMem(dev->dev_PCIDriverObject, gpu->curimage);
    if (gpu->cursorq)
        virtio_free_queue(gpu->cursorq);
    if (gpu->ctrlq)
        virtio_free_queue(gpu->ctrlq);
    virtio_hw_unmap(dev);
    if (VirtIOBase->virtio_HiddPCIDeviceAttrBase)
        OOP_ReleaseAttrBase(IID_Hidd_PCIDevice);
    FreeMem(gpu, sizeof(*gpu));
    return NULL;
}

void VirtioGPU_PreferredSize(struct VirtioGPU *gpu, ULONG *width, ULONG *height)
{
    *width = gpu->prefw;
    *height = gpu->prefh;
}

static ULONG VirtioGPU_NewResource(struct VirtioGPU *gpu, ULONG format, APTR pixels,
                                   ULONG stride, ULONG height)
{
    struct VirtIOBase *VirtIOBase = &gpu->vb;
    struct virtio_gpu_resource_create_2d *create;
    struct virtio_gpu_resource_attach_backing *attach;
    struct virtio_gpu_mem_entry *entry;
    ULONG res;

    ObtainSemaphore(&gpu->lock);
    res = gpu->nextres++;

    /* The host takes the row length from the width */
    create = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, sizeof(*create));
    create->resource_id = res;
    create->format = format;
    create->width = stride / 4;
    create->height = height;
    if (!VirtioGPU_Simple(gpu, sizeof(*create)))
    {
        ReleaseSemaphore(&gpu->lock);
        return 0;
    }

    attach = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING,
                               sizeof(*attach) + sizeof(*entry));
    attach->resource_id = res;
    attach->nr_entries = 1;
    entry = (struct virtio_gpu_mem_entry *)(attach + 1);
    entry->addr = (UQUAD)(IPTR)HIDD_PCIDriver_CPUtoPCI(gpu->dev->dev_PCIDriverObject, pixels);
    entry->length = stride * height;
    if (!VirtioGPU_Simple(gpu, sizeof(*attach) + sizeof(*entry)))
    {
        struct virtio_gpu_resource_unref *unref =
            VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_RESOURCE_UNREF, sizeof(*unref));

        unref->resource_id = res;
        VirtioGPU_Simple(gpu, sizeof(*unref));
        res = 0;
    }
    ReleaseSemaphore(&gpu->lock);

    D(bug("[VirtioGPU] resource %u: %ux%u at %p\n", res, stride / 4, height, pixels));
    return res;
}

ULONG VirtioGPU_CreateResource(struct VirtioGPU *gpu, APTR pixels,
                               ULONG stride, ULONG height)
{
    return VirtioGPU_NewResource(gpu, VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM,
                                 pixels, stride, height);
}

void VirtioGPU_DestroyResource(struct VirtioGPU *gpu, ULONG res)
{
    struct virtio_gpu_resource_detach_backing *detach;
    struct virtio_gpu_resource_unref *unref;

    if (!res)
        return;

    ObtainSemaphore(&gpu->lock);
    detach = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING, sizeof(*detach));
    detach->resource_id = res;
    VirtioGPU_Simple(gpu, sizeof(*detach));

    unref = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_RESOURCE_UNREF, sizeof(*unref));
    unref->resource_id = res;
    VirtioGPU_Simple(gpu, sizeof(*unref));
    ReleaseSemaphore(&gpu->lock);
}

BOOL VirtioGPU_SetScanout(struct VirtioGPU *gpu, ULONG res,
                          ULONG x, ULONG y, ULONG width, ULONG height)
{
    struct virtio_gpu_set_scanout *scanout;
    BOOL ok;

    ObtainSemaphore(&gpu->lock);
    scanout = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_SET_SCANOUT, sizeof(*scanout));
    scanout->scanout_id = 0;
    scanout->resource_id = res;
    if (res)
    {
        scanout->r.x = x;
        scanout->r.y = y;
        scanout->r.width = width;
        scanout->r.height = height;
    }
    ok = VirtioGPU_Simple(gpu, sizeof(*scanout));
    ReleaseSemaphore(&gpu->lock);

    return ok;
}

BOOL VirtioGPU_Flush(struct VirtioGPU *gpu, ULONG res, ULONG stride,
                     ULONG x, ULONG y, ULONG width, ULONG height)
{
    struct virtio_gpu_transfer_to_host_2d *xfer;
    struct virtio_gpu_resource_flush *flush;
    BOOL ok;

    ObtainSemaphore(&gpu->lock);
    xfer = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D, sizeof(*xfer));
    xfer->r.x = x;
    xfer->r.y = y;
    xfer->r.width = width;
    xfer->r.height = height;
    xfer->offset = (UQUAD)y * stride + x * 4;
    xfer->resource_id = res;
    ok = VirtioGPU_Simple(gpu, sizeof(*xfer));

    if (ok)
    {
        flush = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_RESOURCE_FLUSH, sizeof(*flush));
        flush->r.x = x;
        flush->r.y = y;
        flush->r.width = width;
        flush->r.height = height;
        flush->resource_id = res;
        ok = VirtioGPU_Simple(gpu, sizeof(*flush));
    }
    ReleaseSemaphore(&gpu->lock);

    return ok;
}

ULONG *VirtioGPU_CursorImage(struct VirtioGPU *gpu)
{
    return gpu->curimage;
}

/* Queue a cursor command. Caller holds curlock. */
static void VirtioGPU_CursorCommand(struct VirtioGPU *gpu, ULONG type, LONG x, LONG y)
{
    struct virtio_queue *q = gpu->cursorq;
    UWORD idx = q->q_Avail->idx;
    UWORD slot = idx % q->q_Size;
    struct virtio_gpu_update_cursor *cmd = &gpu->curcmd[slot];

    /* Reuse a slot only once the device is done with it */
    while ((UWORD)(idx - q->q_Used->idx) >= q->q_Size)
        __sync_synchronize();

    memset(cmd, 0, sizeof(*cmd));
    cmd->hdr.type = type;
    cmd->x = (x < 0) ? 0 : x;
    cmd->y = (y < 0) ? 0 : y;
    cmd->resource_id = gpu->curvisible ? gpu->curres : 0;
    cmd->hot_x = gpu->curhotx;
    cmd->hot_y = gpu->curhoty;

    q->q_Desc[slot].addr  = gpu->curcmdbus + slot * sizeof(*cmd);
    q->q_Desc[slot].len   = sizeof(*cmd);
    q->q_Desc[slot].flags = 0;
    q->q_Desc[slot].next  = 0;
    q->q_Avail->ring[slot] = slot;

    __sync_synchronize();
    q->q_Avail->idx = idx + 1;
    __sync_synchronize();
    *q->q_Notify = q->q_Index;
}

void VirtioGPU_SetCursor(struct VirtioGPU *gpu, BOOL visible, ULONG hotx, ULONG hoty)
{
    if (!gpu->curimage)
        return;

    if (visible)
    {
        struct virtio_gpu_transfer_to_host_2d *xfer;

        if (!gpu->curres)
            gpu->curres = VirtioGPU_NewResource(gpu, VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM,
                                                gpu->curimage, VIRTIO_GPU_CURSOR_SIZE * 4,
                                                VIRTIO_GPU_CURSOR_SIZE);
        if (!gpu->curres)
            return;

        ObtainSemaphore(&gpu->lock);
        xfer = VirtioGPU_Request(gpu, VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D, sizeof(*xfer));
        xfer->r.width = VIRTIO_GPU_CURSOR_SIZE;
        xfer->r.height = VIRTIO_GPU_CURSOR_SIZE;
        xfer->resource_id = gpu->curres;
        visible = VirtioGPU_Simple(gpu, sizeof(*xfer));
        ReleaseSemaphore(&gpu->lock);
    }

    ObtainSemaphore(&gpu->curlock);
    gpu->curvisible = visible;
    gpu->curhotx = hotx;
    gpu->curhoty = hoty;
    VirtioGPU_CursorCommand(gpu, VIRTIO_GPU_CMD_UPDATE_CURSOR, gpu->curx, gpu->cury);
    ReleaseSemaphore(&gpu->curlock);
}

void VirtioGPU_MoveCursor(struct VirtioGPU *gpu, LONG x, LONG y)
{
    if (!gpu->curimage)
        return;

    ObtainSemaphore(&gpu->curlock);
    gpu->curx = x;
    gpu->cury = y;
    if (gpu->curvisible)
        VirtioGPU_CursorCommand(gpu, VIRTIO_GPU_CMD_MOVE_CURSOR, x, y);
    ReleaseSemaphore(&gpu->curlock);
}
