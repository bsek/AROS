/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Shared scrollbar artwork rendering for window borders and Zune props.
    Input handling, knob geometry and background ownership stay with callers.
*/

#include <aros/libcall.h>
#include <proto/decorator.h>
#include <libraries/decortheme.h>

static BOOL ValidPart(struct DecoratorElement *part, BOOL horizontal, BOOL optional)
{
    struct DecorImage *image = part->de_Image;
    LONG length, thickness;

    if (optional && part->de_SrcSize == 0)
        return TRUE;
    if (!image || !image->ok || !image->subimagescols || !image->subimagesrows)
        return FALSE;
    length = horizontal ? image->w / image->subimagescols : image->h / image->subimagesrows;
    thickness = horizontal ? image->h / image->subimagesrows : image->w / image->subimagescols;
    return thickness > 0 && part->de_SrcOffset >= 0 && part->de_SrcSize > 0 &&
           part->de_SrcOffset <= length && part->de_SrcSize <= length - part->de_SrcOffset;
}

static void DrawPart(struct DecoratorElement *part, struct RastPort *rp,
                     ULONG state, BOOL horizontal, LONG x, LONG y, LONG length,
                     BOOL endcap)
{
    struct DecoratorElement clipped = *part;

    if (length <= 0)
        return;
    /* A short scrollbar may only have room for part of each cap. Keep the
     * outer end of the trailing cap so the visible end remains closed. */
    if (length < clipped.de_SrcSize && endcap)
    {
        clipped.de_SrcOffset += clipped.de_SrcSize - length;
        clipped.de_SrcSize = length;
    }
    DRenderElement(&clipped, rp, state, x, y,
                   horizontal ? length : 0, horizontal ? 0 : length, 0);
}

static void DrawStrip(struct DecoratorElement *parts, struct RastPort *rp,
                      struct Rectangle *rect, ULONG state, BOOL horizontal,
                      BOOL knob)
{
    LONG count = knob ? 5 : 3;
    LONG length = horizontal ? rect->MaxX - rect->MinX + 1 : rect->MaxY - rect->MinY + 1;
    LONG across = horizontal ? rect->MaxY - rect->MinY + 1 : rect->MaxX - rect->MinX + 1;
    LONG thickness = horizontal ? parts[1].de_Image->h / parts[1].de_Image->subimagesrows :
                                  parts[1].de_Image->w / parts[1].de_Image->subimagescols;
    LONG first = parts[0].de_SrcSize;
    LONG last = parts[count - 1].de_SrcSize;
    LONG middle, grip = 0, before, after;
    LONG x = rect->MinX, y = rect->MinY;

    if (horizontal)
        y += (across - thickness) / 2;
    else
        x += (across - thickness) / 2;

    if (first + last > length)
    {
        if (first > (length + 1) / 2)
            first = (length + 1) / 2;
        last = length - first;
        if (last > parts[count - 1].de_SrcSize)
        {
            last = parts[count - 1].de_SrcSize;
            first = length - last;
        }
    }
    middle = length - first - last;
    if (knob && middle > parts[2].de_SrcSize)
        grip = parts[2].de_SrcSize;
    before = grip ? (middle - grip) / 2 : middle;
    after = grip ? middle - grip - before : 0;

    DrawPart(&parts[0], rp, state, horizontal, x, y, first, FALSE);
    if (horizontal) x += first; else y += first;
    DrawPart(&parts[1], rp, state, horizontal, x, y, before, FALSE);
    if (horizontal) x += before; else y += before;
    if (grip)
    {
        DrawPart(&parts[2], rp, state, horizontal, x, y, grip, FALSE);
        if (horizontal) x += grip; else y += grip;
        DrawPart(&parts[3], rp, state, horizontal, x, y, after, FALSE);
        if (horizontal) x += after; else y += after;
    }
    DrawPart(&parts[count - 1], rp, state, horizontal, x, y, last, TRUE);
}

static BOOL FitsStrip(struct DecoratorElement *parts, LONG count,
                      struct Rectangle *rect, BOOL horizontal)
{
    LONG across = horizontal ? rect->MaxY - rect->MinY + 1 : rect->MaxX - rect->MinX + 1;
    LONG i;

    for (i = 0; i < count; i++)
    {
        struct DecorImage *image;
        LONG thickness;
        BOOL optional = i == 0 || i == count - 1 || (count == 5 && i == 2);
        if (!ValidPart(&parts[i], horizontal, optional))
            return FALSE;
        if (optional && parts[i].de_SrcSize == 0)
            continue;
        image = parts[i].de_Image;
        if ((horizontal ? image->subimagesrows : image->subimagescols) < (count == 3 ? 2 : 3))
            return FALSE;
        thickness = horizontal ? image->h / image->subimagesrows : image->w / image->subimagescols;
        if (thickness > across)
            return FALSE;
    }
    return TRUE;
}

/*****************************************************************************
    NAME
        DTDrawScrollbar

    FUNCTION
        Draw a theme's scrollbar track and knob at their native thickness.
        Both rectangles use inclusive coordinates in the destination RastPort.
        The background beneath transparent artwork must already be restored.

        DT_SCROLLBAR_HORIZONTAL selects the horizontal artwork. ACTIVE selects
        active-window colours; PRESSED selects the pressed knob. No allocation,
        font scaling, input handling or persistent drawing state is involved.

        The knob is clipped to the track. Caps are shortened when necessary;
        the central grip is omitted when it does not fit. NULL knob draws only
        the track. Invalid/missing artwork or insufficient thickness returns
        FALSE without drawing, allowing the caller to use a fallback.

    AVAILABILITY
        decortheme.library 2.1
*****************************************************************************/
AROS_LH5(BOOL, DTDrawScrollbar,
    AROS_LHA(struct DecorThemeScreen *, dts, A0),
    AROS_LHA(struct RastPort *, rp, A1),
    AROS_LHA(struct Rectangle *, track, A2),
    AROS_LHA(struct Rectangle *, knob, A3),
    AROS_LHA(ULONG, flags, D0),
    struct Library *, DecorThemeBase, 15, Decortheme)
{
    AROS_LIBFUNC_INIT

    struct DecoratorElement *trackparts, *knobparts;
    struct Rectangle clipped;
    BOOL horizontal = (flags & DT_SCROLLBAR_HORIZONTAL) != 0;
    BOOL drawknob = FALSE;
    ULONG state;

    if (!dts || !rp || !track || track->MaxX < track->MinX || track->MaxY < track->MinY)
        return FALSE;
    trackparts = &dts->dts_Elements[horizontal ? DECOR_ELEM_HContainerLeft : DECOR_ELEM_VContainerTop];
    knobparts = &dts->dts_Elements[horizontal ? DECOR_ELEM_HKnobLeft : DECOR_ELEM_VKnobTop];
    if (!FitsStrip(trackparts, 3, track, horizontal))
        return FALSE;
    if (knob)
    {
        clipped = *knob;
        if (clipped.MinX < track->MinX) clipped.MinX = track->MinX;
        if (clipped.MinY < track->MinY) clipped.MinY = track->MinY;
        if (clipped.MaxX > track->MaxX) clipped.MaxX = track->MaxX;
        if (clipped.MaxY > track->MaxY) clipped.MaxY = track->MaxY;
        drawknob = clipped.MinX <= clipped.MaxX && clipped.MinY <= clipped.MaxY;
        if (drawknob && !FitsStrip(knobparts, 5, &clipped, horizontal))
            return FALSE;
    }

    state = (flags & DT_SCROLLBAR_ACTIVE) ? 0 : 1;
    DrawStrip(trackparts, rp, track, state, horizontal, FALSE);
    if (drawknob)
    {
        state = (flags & DT_SCROLLBAR_PRESSED) ? 1 : ((flags & DT_SCROLLBAR_ACTIVE) ? 0 : 2);
        DrawStrip(knobparts, rp, &clipped, state, horizontal, TRUE);
    }
    return TRUE;

    AROS_LIBFUNC_EXIT
}
