/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Gfx class for virtio-gpu.
*/

#include <aros/asmcall.h>
#include <proto/exec.h>
#include <proto/oop.h>
#include <proto/utility.h>
#include <exec/memory.h>
#include <graphics/driver.h>
#include <hidd/hidd.h>
#include <hidd/gfx.h>
#include <oop/oop.h>

#define DEBUG 0
#include <aros/debug.h>

#include "virtiogpu_intern.h"

#include LC_LIBDEFS_FILE

/* Retire the firmware's display, which UEFI drew through this device */
static void VirtioGPU_Handover(struct TagItem *attrs)
{
    struct DisplayHandover *handover =
        (struct DisplayHandover *)GetTagData(DDRVA_Handover, 0, attrs);
    APTR handle;

    if (!handover)
        return;

    while ((handle = handover->dho_FindDisplay(handover->dho_Context, NULL)))
    {
        if (!handover->dho_ExpungeDisplay(handover->dho_Context, handle))
            break;
        D(bug("[VirtioGPU] boot display 0x%p retired\n", handle));
    }
}

OOP_Object *VirtioGPUGfx__Root__New(OOP_Class *cl, OOP_Object *o, struct pRoot_New *msg)
{
    struct TagItem msgNewTags[] =
    {
        { aHidd_Name            , (IPTR)"virtiogpu.hidd"    },
        { aHidd_HardwareName    , (IPTR)"virtio-gpu 2D"     },
        { aHidd_ProducerName    , (IPTR)"OASIS virtio"      },
        { TAG_MORE              , 0UL                       }
    };
    struct pRoot_New msgNew;

    if (XSD(cl)->gfxhidd)
        return NULL;

    VirtioGPU_Handover(msg->attrList);

    if ((msgNewTags[3].ti_Data = (IPTR)msg->attrList) == 0)
        msgNewTags[3].ti_Tag = TAG_DONE;
    msgNew.mID = msg->mID;
    msgNew.attrList = msgNewTags;

    o = (OOP_Object *)OOP_DoSuperMethod(cl, o, (OOP_Msg)&msgNew);
    if (o)
    {
        struct TagItem displaytags[] =
        {
            { aHidd_Display_GfxHidd, (IPTR)o },
            { TAG_DONE,              0       }
        };

        XSD(cl)->display = OOP_NewObject(XSD(cl)->displayclass, NULL, displaytags);
        if (XSD(cl)->display)
            XSD(cl)->gfxhidd = o;
        else
        {
            OOP_MethodID dispose_mid = XSD(cl)->mid_Dispose;

            OOP_CoerceMethod(cl, o, (OOP_Msg)&dispose_mid);
            o = NULL;
        }
    }

    return o;
}

VOID VirtioGPUGfx__Root__Dispose(OOP_Class *cl, OOP_Object *o, OOP_Msg msg)
{
    OOP_DoSuperMethod(cl, o, msg);
    XSD(cl)->gfxhidd = NULL;
}

VOID VirtioGPUGfx__Root__Get(OOP_Class *cl, OOP_Object *o, struct pRoot_Get *msg)
{
    ULONG idx;

    if (IS_GFX_ATTR(msg->attrID, idx))
    {
        switch (idx)
        {
        case aoHidd_Gfx_NoFrameBuffer:
            *msg->storage = TRUE;
            return;

        case aoHidd_Gfx_DisplayDefault:
            *msg->storage = (IPTR)XSD(cl)->display;
            return;

        case aoHidd_Gfx_SupportsHWCursor:
            *msg->storage = VirtioGPU_CursorImage(XSD(cl)->gpu) ? TRUE : FALSE;
            return;
        }
    }
    OOP_DoSuperMethod(cl, o, (OOP_Msg)msg);
}
