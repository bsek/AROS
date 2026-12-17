#ifndef VIRTIOGPU_HW_H
#define VIRTIOGPU_HW_H

/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: virtio-gpu 2D, after the OASIS Virtio 1.2 specification, 5.7.
          All fields are little endian.
*/

#include <exec/types.h>
#include <exec/libraries.h>
#include <oop/oop.h>

#define VIRTIO_PCI_DEVICEID_GPU                 0x1050

#define VIRTIO_GPU_CMD_GET_DISPLAY_INFO         0x0100
#define VIRTIO_GPU_CMD_RESOURCE_CREATE_2D       0x0101
#define VIRTIO_GPU_CMD_RESOURCE_UNREF           0x0102
#define VIRTIO_GPU_CMD_SET_SCANOUT              0x0103
#define VIRTIO_GPU_CMD_RESOURCE_FLUSH           0x0104
#define VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D      0x0105
#define VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING  0x0106
#define VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING  0x0107
#define VIRTIO_GPU_CMD_UPDATE_CURSOR            0x0300
#define VIRTIO_GPU_CMD_MOVE_CURSOR              0x0301

#define VIRTIO_GPU_RESP_OK_NODATA               0x1100
#define VIRTIO_GPU_RESP_OK_DISPLAY_INFO         0x1101

/* Bytes B, G, R, A / X in memory */
#define VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM        1
#define VIRTIO_GPU_FORMAT_B8G8R8X8_UNORM        2

#define VIRTIO_GPU_CURSOR_SIZE                  64

#define VIRTIO_GPU_MAX_SCANOUTS                 16

struct virtio_gpu_ctrl_hdr
{
    ULONG   type;
    ULONG   flags;
    UQUAD   fence_id;
    ULONG   ctx_id;
    UBYTE   ring_idx;
    UBYTE   padding[3];
};

struct virtio_gpu_rect
{
    ULONG   x, y, width, height;
};

struct virtio_gpu_resp_display_info
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct
    {
        struct virtio_gpu_rect r;
        ULONG   enabled;
        ULONG   flags;
    } pmodes[VIRTIO_GPU_MAX_SCANOUTS];
};

struct virtio_gpu_resource_create_2d
{
    struct virtio_gpu_ctrl_hdr hdr;
    ULONG   resource_id;
    ULONG   format;
    ULONG   width;
    ULONG   height;
};

struct virtio_gpu_resource_unref
{
    struct virtio_gpu_ctrl_hdr hdr;
    ULONG   resource_id;
    ULONG   padding;
};

struct virtio_gpu_set_scanout
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    ULONG   scanout_id;
    ULONG   resource_id;
};

struct virtio_gpu_resource_flush
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    ULONG   resource_id;
    ULONG   padding;
};

struct virtio_gpu_transfer_to_host_2d
{
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_rect r;
    UQUAD   offset;
    ULONG   resource_id;
    ULONG   padding;
};

struct virtio_gpu_mem_entry
{
    UQUAD   addr;
    ULONG   length;
    ULONG   padding;
};

/* Followed by nr_entries struct virtio_gpu_mem_entry */
struct virtio_gpu_resource_attach_backing
{
    struct virtio_gpu_ctrl_hdr hdr;
    ULONG   resource_id;
    ULONG   nr_entries;
};

struct virtio_gpu_resource_detach_backing
{
    struct virtio_gpu_ctrl_hdr hdr;
    ULONG   resource_id;
    ULONG   padding;
};

struct virtio_gpu_update_cursor
{
    struct virtio_gpu_ctrl_hdr hdr;
    ULONG   scanout_id;
    ULONG   x, y;
    ULONG   padding;
    ULONG   resource_id;
    ULONG   hot_x, hot_y;
    ULONG   padding2;
};

/* What the rest of the driver sees of the device */
struct VirtioGPU;

struct VirtioGPU *VirtioGPU_Open(struct Library *oopbase, OOP_Object *pcidev);
void VirtioGPU_PreferredSize(struct VirtioGPU *gpu, ULONG *width, ULONG *height);
/* A resource showing pixels, rows of stride bytes; 0 on failure */
ULONG VirtioGPU_CreateResource(struct VirtioGPU *gpu, APTR pixels,
                               ULONG stride, ULONG height);
void VirtioGPU_DestroyResource(struct VirtioGPU *gpu, ULONG res);
/* Show part of a resource; res 0 turns the display off */
BOOL VirtioGPU_SetScanout(struct VirtioGPU *gpu, ULONG res,
                          ULONG x, ULONG y, ULONG width, ULONG height);
/* Copy a rectangle to the host and redraw it */
BOOL VirtioGPU_Flush(struct VirtioGPU *gpu, ULONG res, ULONG stride,
                     ULONG x, ULONG y, ULONG width, ULONG height);
/* Cursor; NULL if the device has no cursor queue */
ULONG *VirtioGPU_CursorImage(struct VirtioGPU *gpu);
/* Upload the image (64x64 BGRA) and show it; FALSE hides the cursor */
void VirtioGPU_SetCursor(struct VirtioGPU *gpu, BOOL visible, ULONG hotx, ULONG hoty);
void VirtioGPU_MoveCursor(struct VirtioGPU *gpu, LONG x, LONG y);

#endif /* VIRTIOGPU_HW_H */
