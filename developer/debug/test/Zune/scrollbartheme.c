/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Compare themed Zune scrollbars with the native window-border scrollbars.
    Resize, drag the knobs, hold arrow buttons, and activate another window.
*/

#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <clib/alib_protos.h>
#include <libraries/mui.h>

struct Library *MUIMasterBase;

static Object *MakeBar(BOOL horizontal, LONG border, LONG visible, LONG length)
{
    return MUI_NewObject(MUIC_Scrollbar,
        MUIA_Group_Horiz, horizontal,
        MUIA_Prop_Horiz, horizontal,
        MUIA_Prop_Entries, 100,
        MUIA_Prop_Visible, visible,
        MUIA_Prop_First, 0,
        MUIA_Prop_UseWinBorder, border,
        MUIA_Scrollbar_Type, MUIV_Scrollbar_Type_Top,
        length ? (horizontal ? MUIA_FixWidth : MUIA_FixHeight) : TAG_IGNORE, length,
        TAG_DONE);
}

int main(void)
{
    Object *app, *window, *vertical, *horizontal, *visible;
    Object *border_v, *border_h;
    IPTR opened = FALSE;
    ULONG signals = 0;

    MUIMasterBase = OpenLibrary("muimaster.library", 19);
    if (!MUIMasterBase)
        return RETURN_FAIL;

    app = ApplicationObject,
        MUIA_Application_Title, (IPTR)"Scrollbar theme comparison",
        SubWindow, window = WindowObject,
            MUIA_Window_Title, (IPTR)"Zune and window scrollbar comparison",
            MUIA_Window_Activate, TRUE,
            MUIA_Window_UseRightBorderScroller, TRUE,
            MUIA_Window_UseBottomBorderScroller, TRUE,
            WindowContents, VGroup,
                Child, TextObject,
                    MUIA_Text_Contents, (IPTR)"Compare the Zune controls with the right and bottom window borders.",
                End,
                Child, TextObject,
                    MUIA_Text_Contents, (IPTR)"Drag knobs, hold arrows, resize, cover/uncover, and change active window.",
                End,
                Child, border_v = MakeBar(FALSE, MUIV_Prop_UseWinBorder_Right, 25, 0),
                Child, border_h = MakeBar(TRUE, MUIV_Prop_UseWinBorder_Bottom, 25, 0),
                Child, HGroup,
                    Child, vertical = MakeBar(FALSE, MUIV_Prop_UseWinBorder_None, 25, 180),
                    Child, VGroup,
                        Child, TextObject,
                            MUIA_Text_Contents, (IPTR)"Visible entries (1-100):",
                        End,
                        Child, visible = SliderObject,
                            MUIA_Numeric_Min, 1,
                            MUIA_Numeric_Max, 100,
                            MUIA_Numeric_Value, 25,
                        End,
                        Child, HVSpace,
                        Child, TextObject,
                            MUIA_Text_Contents, (IPTR)"Short track and small knob:",
                        End,
                        Child, MakeBar(TRUE, MUIV_Prop_UseWinBorder_None, 1, 60),
                        Child, TextObject,
                            MUIA_Text_Contents, (IPTR)"All entries visible:",
                        End,
                        Child, MakeBar(TRUE, MUIV_Prop_UseWinBorder_None, 100, 0),
                        Child, HVSpace,
                    End,
                End,
                Child, horizontal = MakeBar(TRUE, MUIV_Prop_UseWinBorder_None, 25, 0),
            End,
        End,
    End;

    if (!app)
    {
        CloseLibrary(MUIMasterBase);
        return RETURN_FAIL;
    }
    DoMethod(window, MUIM_Notify, MUIA_Window_CloseRequest, TRUE,
        (IPTR)app, 2, MUIM_Application_ReturnID, MUIV_Application_ReturnID_Quit);
    {
        Object *bars[] = {vertical, horizontal, border_v, border_h};
        unsigned i;
        for (i = 0; i < sizeof(bars) / sizeof(bars[0]); i++)
            DoMethod(visible, MUIM_Notify, MUIA_Numeric_Value, MUIV_EveryTime,
                (IPTR)bars[i], 3, MUIM_Set, MUIA_Prop_Visible, MUIV_TriggerValue);
    }
    set(window, MUIA_Window_Open, TRUE);
    get(window, MUIA_Window_Open, &opened);
    if (opened)
    {
        while (DoMethod(app, MUIM_Application_NewInput, (IPTR)&signals) != MUIV_Application_ReturnID_Quit)
        {
            if (signals)
            {
                signals = Wait(signals | SIGBREAKF_CTRL_C);
                if (signals & SIGBREAKF_CTRL_C)
                    break;
            }
        }
    }
    MUI_DisposeObject(app);
    CloseLibrary(MUIMasterBase);
    return opened ? RETURN_OK : RETURN_FAIL;
}
