/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Bitmap class for virtio-gpu. Displayable bitmaps are plain
          chunky bitmaps whose buffer is also the backing of a host
          resource, so showing one needs no copy.
*/

#include <proto/exec.h>
#include <proto/oop.h>
#include <proto/utility.h>
#include <exec/memory.h>
#include <hidd/gfx.h>
#include <oop/oop.h>

#define DEBUG 0
#include <aros/debug.h>

#include "virtiogpu_intern.h"

#include LC_LIBDEFS_FILE

void VirtioGPU_Damage(struct VirtioGPUGfx_staticdata *xsd,
                      LONG x1, LONG y1, LONG x2, LONG y2)
{
    if (x1 < xsd->dx1) xsd->dx1 = x1;
    if (y1 < xsd->dy1) xsd->dy1 = y1;
    if (x2 > xsd->dx2) xsd->dx2 = x2;
    if (y2 > xsd->dy2) xsd->dy2 = y2;
    Signal(xsd->flushtask, SIGBREAKF_CTRL_F);
}

void VirtioGPU_ShowBitMap(struct VirtioGPUGfx_staticdata *xsd,
                          struct VirtioGPUBitMapData *data)
{
    /* The host can't show beyond the bitmap: keep the window inside it */
    data->scan_w = (data->disp_width < data->width) ? data->disp_width : data->width;
    data->scan_h = (data->disp_height < data->height) ? data->disp_height : data->height;
    data->scan_x = -data->xoffset;
    data->scan_y = -data->yoffset;
    if (data->scan_x > data->width - data->scan_w) data->scan_x = data->width - data->scan_w;
    if (data->scan_y > data->height - data->scan_h) data->scan_y = data->height - data->scan_h;
    if (data->scan_x < 0) data->scan_x = 0;
    if (data->scan_y < 0) data->scan_y = 0;

    /* A buffer reallocated by the superclass needs a new resource */
    if (data->resource && data->res_pixels != data->pixels)
    {
        VirtioGPU_DestroyResource(xsd->gpu, data->resource);
        data->resource = 0;
    }
    if (!data->resource)
    {
        data->resource = VirtioGPU_CreateResource(xsd->gpu, data->pixels,
                                                  data->stride, data->height);
        data->res_pixels = data->pixels;
    }
    if (!data->resource)
        return;

    VirtioGPU_SetScanout(xsd->gpu, data->resource, data->scan_x, data->scan_y,
                         data->scan_w, data->scan_h);
    VirtioGPU_Damage(xsd, data->scan_x, data->scan_y,
                     data->scan_x + data->scan_w, data->scan_y + data->scan_h);
}

static void VirtioGPUBM_ReadBuffer(OOP_Class *cl, OOP_Object *o,
                                   struct VirtioGPUBitMapData *data)
{
    IPTR val = 0;

    OOP_GetAttr(o, aHidd_ChunkyBM_Buffer, &val);
    data->pixels = (UBYTE *)val;
    OOP_GetAttr(o, aHidd_BitMap_BytesPerRow, &val);
    data->stride = val;
}

OOP_Object *VirtioGPUBM__Root__New(OOP_Class *cl, OOP_Object *o, struct pRoot_New *msg)
{
    o = (OOP_Object *)OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);
    if (o)
    {
        struct VirtioGPUBitMapData *data = OOP_INST_DATA(cl, o);
        OOP_Object *display = NULL, *dmenum = NULL, *sync = NULL, *pf = NULL;
        HIDDT_ModeID modeid = vHidd_ModeID_Invalid;

        OOP_GetAttr(o, aHidd_BitMap_Display, (IPTR *)&display);
        OOP_GetAttr(o, aHidd_BitMap_ModeID, &modeid);
        OOP_GetAttr(display, aHidd_Display_DMEnumerator, (IPTR *)&dmenum);
        HIDD_DMEnum_GetMode(dmenum, modeid, &sync, &pf);

        data->width       = OOP_GET(o, aHidd_BitMap_Width);
        data->height      = OOP_GET(o, aHidd_BitMap_Height);
        data->disp_width  = OOP_GET(sync, aHidd_Sync_HDisp);
        data->disp_height = OOP_GET(sync, aHidd_Sync_VDisp);
        VirtioGPUBM_ReadBuffer(cl, o, data);
    }

    return o;
}

VOID VirtioGPUBM__Root__Dispose(OOP_Class *cl, OOP_Object *o, OOP_Msg msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);
    struct VirtioGPUBitMapData *data = OOP_INST_DATA(cl, o);

    ObtainSemaphore(&xsd->lock);
    if (xsd->shown == data)
    {
        VirtioGPU_SetScanout(xsd->gpu, 0, 0, 0, 0, 0);
        xsd->shown = NULL;
        xsd->visible = NULL;
    }
    ReleaseSemaphore(&xsd->lock);

    VirtioGPU_DestroyResource(xsd->gpu, data->resource);

    OOP_DoSuperMethod(cl, o, msg);
}

VOID VirtioGPUBM__Root__Get(OOP_Class *cl, OOP_Object *o, struct pRoot_Get *msg)
{
    struct VirtioGPUBitMapData *data = OOP_INST_DATA(cl, o);
    ULONG idx;

    if (IS_BM_ATTR(msg->attrID, idx) && idx == aoHidd_BitMap_Visible)
    {
        *msg->storage = data->disp;
        return;
    }
    OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);
}

VOID VirtioGPUBM__Root__Set(OOP_Class *cl, OOP_Object *o, struct pRoot_Set *msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);
    struct VirtioGPUBitMapData *data = OOP_INST_DATA(cl, o);
    IPTR xoffset = data->xoffset, yoffset = data->yoffset;
    LONG visible = GetTagData(aHidd_BitMap_Visible, -1, msg->attrList);
    BOOL show;

    OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);

    /* The superclass validates the offsets */
    OOP_GetAttr(o, aHidd_BitMap_LeftEdge, &xoffset);
    OOP_GetAttr(o, aHidd_BitMap_TopEdge, &yoffset);

    ObtainSemaphore(&xsd->lock);
    VirtioGPUBM_ReadBuffer(cl, o, data);
    show = (visible == TRUE && !data->disp);
    if (visible != -1)
    {
        data->disp = visible;
        if (visible)
            xsd->shown = data;
        else if (xsd->shown == data)
            xsd->shown = NULL;
    }
    if ((LONG)xoffset != data->xoffset || (LONG)yoffset != data->yoffset)
    {
        data->xoffset = xoffset;
        data->yoffset = yoffset;
        show = data->disp;
    }
    if (show)
        VirtioGPU_ShowBitMap(xsd, data);
    ReleaseSemaphore(&xsd->lock);
}

VOID VirtioGPUBM__Hidd_BitMap__UpdateRect(OOP_Class *cl, OOP_Object *o, struct pHidd_BitMap_UpdateRect *msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);
    struct VirtioGPUBitMapData *data = OOP_INST_DATA(cl, o);

    ObtainSemaphore(&xsd->lock);
    if (data->disp)
        VirtioGPU_Damage(xsd, msg->x, msg->y, msg->x + msg->width, msg->y + msg->height);
    ReleaseSemaphore(&xsd->lock);
}
