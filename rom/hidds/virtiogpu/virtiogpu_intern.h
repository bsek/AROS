#ifndef VIRTIOGPU_INTERN_H
#define VIRTIOGPU_INTERN_H

/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: virtio-gpu Gfx private data.
*/

#include <exec/libraries.h>
#include <exec/semaphores.h>
#include <exec/interrupts.h>
#include <oop/oop.h>
#include <hidd/gfx.h>

#include "virtiogpu_hw.h"

#define CLID_Hidd_Gfx_VirtioGPU         "hidd.gfx.virtiogpu"
#define CLID_Hidd_Display_VirtioGPU     "hidd.display.virtiogpu"
#define CLID_Hidd_BitMap_VirtioGPU      "hidd.bitmap.virtiogpu"

#define ATTRBASES_NUM 8

struct VirtioGPUGfx_staticdata
{
    OOP_Class               *basebm;
    OOP_Class               *gfxclass;
    OOP_Class               *displayclass;
    OOP_Class               *bmclass;
    OOP_Object              *gfxhidd;
    OOP_Object              *display;
    OOP_Object              *visible;       /* Bitmap passed to Show() */
    struct VirtioGPUBitMapData *shown;      /* Its data, on the scanout */

    struct VirtioGPU        *gpu;
    struct Task             *flushtask;

    /* Guards visible, shown and the damage below */
    struct SignalSemaphore  lock;
    LONG                    dx1, dy1, dx2, dy2;

    /* Pointer state as graphics last set it */
    BOOL                    cur_visible;
    BOOL                    cur_shape;
    ULONG                   cur_hotx, cur_hoty;

    OOP_MethodID            mid_Dispose;
    OOP_AttrBase            attrBases[ATTRBASES_NUM];
};

struct VirtioGPUGfxBase
{
    struct Library library;
    struct VirtioGPUGfx_staticdata vsd;
};

struct VirtioGPUGfxHiddData
{
    ULONG           pad;
};

struct VirtioGPUDisplayData
{
    struct TagItem  *modetags;
    APTR            syncs;
};

struct VirtioGPUBitMapData
{
    UBYTE           *pixels;
    ULONG           stride;
    LONG            width, height;
    LONG            disp_width, disp_height;
    LONG            xoffset, yoffset;
    LONG            scan_x, scan_y;     /* Shown part of the bitmap */
    LONG            scan_w, scan_h;
    UBYTE           *res_pixels;        /* What the resource was made on */
    ULONG           resource;
    BOOL            disp;
};

#define XSD(cl) (&((struct VirtioGPUGfxBase *)cl->UserData)->vsd)

#define IS_BM_ATTR(attr, idx) (((idx) = (attr) - HiddBitMapAttrBase) < num_Hidd_BitMap_Attrs)

#undef HiddChunkyBMAttrBase
#undef HiddBitMapAttrBase
#undef HiddGfxAttrBase
#undef HiddPixFmtAttrBase
#undef HiddSyncAttrBase
#undef HiddAttrBase
#undef HiddDisplayAttrBase
#undef HiddDMEnumAttrBase

/* In the order of interfaces[] in virtiogpu_init.c */
#define HiddChunkyBMAttrBase    XSD(cl)->attrBases[0]
#define HiddBitMapAttrBase      XSD(cl)->attrBases[1]
#define HiddGfxAttrBase         XSD(cl)->attrBases[2]
#define HiddPixFmtAttrBase      XSD(cl)->attrBases[3]
#define HiddSyncAttrBase        XSD(cl)->attrBases[4]
#define HiddAttrBase            XSD(cl)->attrBases[5]
#define HiddDisplayAttrBase     XSD(cl)->attrBases[6]
#define HiddDMEnumAttrBase      XSD(cl)->attrBases[7]

/* Bitmap coordinates; the caller holds xsd->lock */
void VirtioGPU_Damage(struct VirtioGPUGfx_staticdata *xsd,
                      LONG x1, LONG y1, LONG x2, LONG y2);
/* Put a bitmap on the scanout; the caller holds xsd->lock */
void VirtioGPU_ShowBitMap(struct VirtioGPUGfx_staticdata *xsd,
                          struct VirtioGPUBitMapData *data);

#endif /* VIRTIOGPU_INTERN_H */
