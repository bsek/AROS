/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Display class for virtio-gpu.
*/

#include <proto/exec.h>
#include <proto/oop.h>
#include <proto/utility.h>
#include <exec/memory.h>
#include <hidd/hidd.h>
#include <hidd/gfx.h>
#include <oop/oop.h>
#include <string.h>

#define DEBUG 0
#include <aros/debug.h>

#include "virtiogpu_intern.h"

#include LC_LIBDEFS_FILE

/* The host scans out any size; offer the common ones */
static const UWORD std_modes[][2] =
{
    {  640,  480 }, {  800,  600 }, { 1024,  768 }, { 1280,  720 },
    { 1280,  800 }, { 1280, 1024 }, { 1440,  900 }, { 1600,  900 },
    { 1680, 1050 }, { 1920, 1080 }, { 1920, 1200 }, { 2560, 1440 }
};
#define NUM_STD_MODES (sizeof(std_modes) / sizeof(std_modes[0]))

#define SYNC_TAGS   6

static void VirtioGPU_SetSync(OOP_Class *cl, struct TagItem *sync, ULONG w, ULONG h)
{
    sync[0].ti_Tag = aHidd_Sync_PixelClock; sync[0].ti_Data = 60 * w * h;
    sync[1].ti_Tag = aHidd_Sync_HDisp;      sync[1].ti_Data = w;
    sync[2].ti_Tag = aHidd_Sync_VDisp;      sync[2].ti_Data = h;
    sync[3].ti_Tag = aHidd_Sync_HTotal;     sync[3].ti_Data = w;
    sync[4].ti_Tag = aHidd_Sync_VTotal;     sync[4].ti_Data = h;
    sync[5].ti_Tag = TAG_DONE;              sync[5].ti_Data = 0;
}

OOP_Object *VirtioGPUDisplay__Root__New(OOP_Class *cl, OOP_Object *o, struct pRoot_New *msg)
{
    struct TagItem pftags[] =
    {
        { aHidd_PixFmt_RedShift,      8                         },
        { aHidd_PixFmt_GreenShift,    16                        },
        { aHidd_PixFmt_BlueShift,     24                        },
        { aHidd_PixFmt_AlphaShift,    0                         },
        { aHidd_PixFmt_RedMask,       0x00FF0000                },
        { aHidd_PixFmt_GreenMask,     0x0000FF00                },
        { aHidd_PixFmt_BlueMask,      0x000000FF                },
        { aHidd_PixFmt_AlphaMask,     0                         },
        { aHidd_PixFmt_ColorModel,    vHidd_ColorModel_TrueColor },
        { aHidd_PixFmt_Depth,         24                        },
        { aHidd_PixFmt_BytesPerPixel, 4                         },
        { aHidd_PixFmt_BitsPerPixel,  24                        },
        { aHidd_PixFmt_StdPixFmt,     vHidd_StdPixFmt_BGR032    },
        { aHidd_PixFmt_BitMapType,    vHidd_BitMapType_Chunky   },
        { TAG_DONE,                   0                         }
    };
    struct TagItem dispTags[] =
    {
        { aHidd_Display_ModeTags, 0 },
        { TAG_MORE,               0 }
    };
    struct pRoot_New newMsg;
    struct TagItem *modetags, *syncs;
    ULONG prefw, prefh, n = 0, i;

    if (XSD(cl)->display)
        return NULL;

    VirtioGPU_PreferredSize(XSD(cl)->gpu, &prefw, &prefh);

    /* Pixel format, description, modes, end */
    modetags = AllocVec(sizeof(struct TagItem) * (NUM_STD_MODES + 4), MEMF_CLEAR);
    syncs = AllocVec(sizeof(struct TagItem) * SYNC_TAGS * (NUM_STD_MODES + 1), MEMF_CLEAR);
    if (!modetags || !syncs)
    {
        FreeVec(modetags);
        FreeVec(syncs);
        return NULL;
    }

    modetags[0].ti_Tag = aHidd_DMEnum_PixFmtTags;
    modetags[0].ti_Data = (IPTR)pftags;
    modetags[1].ti_Tag = aHidd_Sync_Description;
    modetags[1].ti_Data = (IPTR)"VirtIO:%hx%v";

    /* The host's own size first */
    VirtioGPU_SetSync(cl, &syncs[0], prefw, prefh);
    modetags[2].ti_Tag = aHidd_DMEnum_SyncTags;
    modetags[2].ti_Data = (IPTR)&syncs[0];
    n = 1;
    for (i = 0; i < NUM_STD_MODES; i++)
    {
        if (std_modes[i][0] == prefw && std_modes[i][1] == prefh)
            continue;
        VirtioGPU_SetSync(cl, &syncs[n * SYNC_TAGS], std_modes[i][0], std_modes[i][1]);
        modetags[2 + n].ti_Tag = aHidd_DMEnum_SyncTags;
        modetags[2 + n].ti_Data = (IPTR)&syncs[n * SYNC_TAGS];
        n++;
    }
    modetags[2 + n].ti_Tag = TAG_DONE;

    dispTags[0].ti_Data = (IPTR)modetags;
    if ((dispTags[1].ti_Data = (IPTR)msg->attrList) == 0)
        dispTags[1].ti_Tag = TAG_DONE;
    newMsg.mID = msg->mID;
    newMsg.attrList = dispTags;

    o = (OOP_Object *)OOP_DoSuperMethod(cl, o, (OOP_Msg)&newMsg);
    if (o)
    {
        struct VirtioGPUDisplayData *data = OOP_INST_DATA(cl, o);

        data->modetags = modetags;
        data->syncs = syncs;
    }
    else
    {
        FreeVec(modetags);
        FreeVec(syncs);
    }

    return o;
}

VOID VirtioGPUDisplay__Root__Dispose(OOP_Class *cl, OOP_Object *o, OOP_Msg msg)
{
    struct VirtioGPUDisplayData *data = OOP_INST_DATA(cl, o);

    OOP_DoSuperMethod(cl, o, msg);
    FreeVec(data->modetags);
    FreeVec(data->syncs);
}

VOID VirtioGPUDisplay__Root__Get(OOP_Class *cl, OOP_Object *o, struct pRoot_Get *msg)
{
    ULONG idx;

    Hidd_Switch (msg->attrID, idx)
    {
    case aoHidd_Name:
        *msg->storage = (IPTR)"virtio-gpu Display";
        return;
    }

    OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);
}

OOP_Object *VirtioGPUDisplay__Hidd_Display__CreateObject(OOP_Class *cl, OOP_Object *o, struct pHidd_Display_CreateObject *msg)
{
    struct TagItem tags[2] =
    {
        { TAG_IGNORE, 0                   },
        { TAG_MORE,   (IPTR)msg->attrList }
    };
    struct pHidd_Display_CreateObject p;

    if (msg->cl != XSD(cl)->basebm)
        return (OOP_Object *)OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);

    if (GetTagData(aHidd_BitMap_Displayable, FALSE, msg->attrList))
    {
        /* Only displayable bitmaps are ours */
        tags[0].ti_Tag  = aHidd_BitMap_ClassPtr;
        tags[0].ti_Data = (IPTR)XSD(cl)->bmclass;
    }
    else
    {
        /* Their friends are plain chunky bitmaps */
        OOP_Object *friend = (OOP_Object *)GetTagData(aHidd_BitMap_Friend, 0, msg->attrList);

        if (friend && OOP_OCLASS(friend) == XSD(cl)->bmclass)
        {
            tags[0].ti_Tag  = aHidd_BitMap_ClassID;
            tags[0].ti_Data = (IPTR)CLID_Hidd_ChunkyBM;
        }
    }

    p.mID = msg->mID;
    p.cl = msg->cl;
    p.attrList = tags;

    return (OOP_Object *)OOP_DoSuperMethod(cl, o, (OOP_Msg)&p);
}

OOP_Object *VirtioGPUDisplay__Hidd_Display__Show(OOP_Class *cl, OOP_Object *o, struct pHidd_Display_Show *msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);
    struct TagItem tags[] =
    {
        {aHidd_BitMap_Visible, FALSE},
        {TAG_DONE            , 0    }
    };

    /*
     * The bitmap may be the base class' software cursor wrapper, so let
     * the bitmap itself act on Visible: the wrapper forwards it.
     */
    ObtainSemaphore(&xsd->lock);
    if (xsd->visible)
        OOP_SetAttrs(xsd->visible, tags);
    xsd->visible = msg->bitMap;
    if (msg->bitMap)
    {
        tags[0].ti_Data = TRUE;
        OOP_SetAttrs(msg->bitMap, tags);
    }
    else
        VirtioGPU_SetScanout(xsd->gpu, 0, 0, 0, 0, 0);
    ReleaseSemaphore(&xsd->lock);

    return msg->bitMap;
}

/* The Workbench opens at the size the host asks for */
VOID VirtioGPUDisplay__Hidd_Display__NominalDimensions(OOP_Class *cl, OOP_Object *o, struct pHidd_Display_NominalDimensions *msg)
{
    ULONG w, h;

    OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);

    VirtioGPU_PreferredSize(XSD(cl)->gpu, &w, &h);
    if (msg->width)
        *msg->width = w;
    if (msg->height)
        *msg->height = h;
}

static void VirtioGPU_UpdateCursor(struct VirtioGPUGfx_staticdata *xsd)
{
    VirtioGPU_SetCursor(xsd->gpu, xsd->cur_visible && xsd->cur_shape,
                        xsd->cur_hotx, xsd->cur_hoty);
}

BOOL VirtioGPUDisplay__Hidd_Display__SetCursorShape(OOP_Class *cl, OOP_Object *o, struct pHidd_Display_SetCursorShape *msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);
    ULONG *image = VirtioGPU_CursorImage(xsd->gpu);
    IPTR width = 0, height = 0;

    if (!image)
        return (BOOL)OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);

    xsd->cur_shape = FALSE;
    if (msg->shape)
    {
        OOP_GetAttr(msg->shape, aHidd_BitMap_Width, &width);
        OOP_GetAttr(msg->shape, aHidd_BitMap_Height, &height);
        if (width > VIRTIO_GPU_CURSOR_SIZE)
            width = VIRTIO_GPU_CURSOR_SIZE;
        if (height > VIRTIO_GPU_CURSOR_SIZE)
            height = VIRTIO_GPU_CURSOR_SIZE;

        memset(image, 0, VIRTIO_GPU_CURSOR_SIZE * VIRTIO_GPU_CURSOR_SIZE * 4);
        HIDD_BM_GetImage(msg->shape, (UBYTE *)image, VIRTIO_GPU_CURSOR_SIZE * 4,
                         0, 0, width, height, vHidd_StdPixFmt_BGRA32);

        /* The offsets lead from the hotspot to the corner */
        xsd->cur_hotx = (msg->xoffset < 0) ? -msg->xoffset : 0;
        xsd->cur_hoty = (msg->yoffset < 0) ? -msg->yoffset : 0;
        xsd->cur_shape = TRUE;
    }
    VirtioGPU_UpdateCursor(xsd);

    return TRUE;
}

BOOL VirtioGPUDisplay__Hidd_Display__SetCursorPos(OOP_Class *cl, OOP_Object *o, struct pHidd_Display_SetCursorPos *msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);

    if (!VirtioGPU_CursorImage(xsd->gpu))
        return (BOOL)OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);

    VirtioGPU_MoveCursor(xsd->gpu, msg->x, msg->y);
    return TRUE;
}

VOID VirtioGPUDisplay__Hidd_Display__SetCursorVisible(OOP_Class *cl, OOP_Object *o, struct pHidd_Display_SetCursorVisible *msg)
{
    struct VirtioGPUGfx_staticdata *xsd = XSD(cl);

    if (!VirtioGPU_CursorImage(xsd->gpu))
    {
        OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);
        return;
    }

    xsd->cur_visible = msg->visible;
    VirtioGPU_UpdateCursor(xsd);
}
