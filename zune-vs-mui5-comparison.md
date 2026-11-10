# Zune vs. MUI 5 — funksjonalitetssammenligning

Sammenligning av attributter (`MUIA_*`) og metoder (`MUIM_*`) mellom AROS' Zune
(`workbench/libs/muimaster/classes/`) og ekte Amiga Magic User Interface 5
(referanse: [amiga-mui/muidev wiki](https://github.com/amiga-mui/muidev/wiki),
autodocs for `muimaster.library`).

For hver klasse: en tabell med MUI5s dokumenterte attributter/metoder og om
Zune støtter dem (Yes/Partial/No), samt en liste over Zune/AROS-spesifikke
utvidelser som ikke finnes i ekte MUI5.

Generert 2026-09-11 ved å lese Zune-kildekoden og MUI5-autodocs parallelt via
8 delagenter, én seksjon per klassegruppe.

---


---

# Zune vs MUI5 — Class Comparison (Batch 1)

Source: `/Users/bsek/src/aros/raspi_aarch64/workbench/libs/muimaster/classes/`
Reference: MUI5 wiki (https://github.com/amiga-mui/muidev/wiki/MUI_<Class>)

Legend: **Yes** = attribute/method is read in OM_GET or dispatched/acted upon in OM_SET/method dispatch. **Partial** = defined/stored but not fully implemented (e.g. stored but no behavior, or only get/only set). **No** = not found anywhere in the class's .c/.h.

## Group

Files: `group.c`, `group.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Group_ActivePage | V5 | Yes | full page-mode support |
| MUIA_Group_Child | V4 | Yes | via OM_NEW/Insert |
| MUIA_Group_ChildCount | V20 | Yes | AROS added own define (0x80420322), handled in OM_GET |
| MUIA_Group_ChildList | V4 | Yes | |
| MUIA_Group_Columns | V4 | Yes | |
| MUIA_Group_Forward | V11 | Yes | |
| MUIA_Group_ForwardDepth | V20 | No | not found |
| MUIA_Group_Horiz | V4 | Yes | |
| MUIA_Group_HorizCenter | V20 | No | not found |
| MUIA_Group_HorizSpacing | V4 | Yes | |
| MUIA_Group_LayoutHook | V11 | Yes | |
| MUIA_Group_PageMode | V5 | Yes | |
| MUIA_Group_Rows | V4 | Yes | |
| MUIA_Group_SameHeight | V4 | Yes | |
| MUIA_Group_SameSize | V4 | Yes | |
| MUIA_Group_SameWidth | V4 | Yes | |
| MUIA_Group_Spacing | V4 | Yes | |
| MUIA_Group_VertCenter | V20 | No | not found |
| MUIA_Group_VertSpacing | V4 | Yes | |
| MUIM_Group_AddHead | V8 | Yes | |
| MUIM_Group_AddTail | V8 | Yes | |
| MUIM_Group_ExitChange | V11 | Yes | |
| MUIM_Group_ExitChange2 | PRIV/V12 | Yes | private, flags variant, dispatched |
| MUIM_Group_InitChange | V11 | Yes | |
| MUIM_Group_MoveMember | V16 | No | not found |
| MUIM_Group_Remove | V8 | Yes | |
| MUIM_Group_Reorder | V21 | No | not found |
| MUIM_Group_Sort | V4 | Yes | |

Zune-only extensions:
- `MUIA_Group_Virtual` — makes group scrollable/virtual (AROS/Zune addition)
- `MUIM_Group_DoMethodNoForward` — internal helper to bypass attribute forwarding

## Area

Files: `area.c`, `area.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Background | V4 | Yes | |
| MUIA_BottomEdge | V4 | Yes | |
| MUIA_ContextMenu | V11 | Yes | |
| MUIA_ContextMenuHook | V20 | No | not found |
| MUIA_ContextMenuTrigger | V11 | Yes | |
| MUIA_ControlChar | V4 | Yes | |
| MUIA_CycleChain | V11 | Yes | |
| MUIA_Disabled | V4 | Yes | |
| MUIA_DoubleBuffer | V20 | Yes | defined + handled |
| MUIA_DoubleClick | V20 | No | not found in area (list/listview has own) |
| MUIA_Draggable | V11 | Yes | |
| MUIA_Dropable | V11 | Yes | |
| MUIA_Font | V4 | Yes | |
| MUIA_Frame | V4 | Yes | |
| MUIA_FrameDynamic | V20 | No | not found |
| MUIA_FrameTitle | V4 | Yes | |
| MUIA_FrameVisible | V20 | No | not found |
| MUIA_Height | V4 | Yes | |
| MUIA_HorizDisappear | V11 | Yes | |
| MUIA_HorizWeight | V4 | Yes | |
| MUIA_InnerBottom/Left/Right/Top | V4 | Yes | |
| MUIA_InputMode | V4 | Yes | |
| MUIA_KnowsDisabled | V20 | No | not found |
| MUIA_LeftEdge | V4 | Yes | |
| MUIA_MaxHeight | V11 | Yes | |
| MUIA_MaxWidth | V11 | Yes | |
| MUIA_MinHeight | V20 | No | not found |
| MUIA_MinWidth | V20 | No | not found |
| MUIA_PointerType | V20 | No | not found |
| MUIA_Pressed | V4 | Yes | |
| MUIA_RightEdge | V4 | Yes | |
| MUIA_Selected | V4 | Yes | |
| MUIA_ShortHelp | V11 | Yes | |
| MUIA_ShowMe | V4 | Yes | |
| MUIA_ShowSelState | V4 | Yes | |
| MUIA_TextColor | V22 | No | not found |
| MUIA_Timer | V4 | Yes | |
| MUIA_TopEdge | V4 | Yes | |
| MUIA_VertDisappear | V11 | Yes | |
| MUIA_VertWeight | V4 | Yes | |
| MUIA_Weight | V4 | Yes | |
| MUIA_Width | V4 | Yes | |
| MUIA_Window | V4 | Yes | |
| MUIA_WindowObject | V4 | Yes | |
| MUIM_AskMinMax | V4 | Yes | |
| MUIM_Cleanup | V4 | Yes | |
| MUIM_ContextMenuAdd | V20 | No | not found |
| MUIM_ContextMenuBuild | V11 | Yes | |
| MUIM_ContextMenuChoice | V11 | Yes | |
| MUIM_CreateBubble | V18 | Yes | |
| MUIM_CreateDragImage | V18 | Yes | |
| MUIM_CreateShortHelp | V11 | Yes | |
| MUIM_DeleteBubble | V18 | Yes | |
| MUIM_DeleteDragImage | V18 | Yes | |
| MUIM_DeleteShortHelp | V11 | Yes | |
| MUIM_DoDrag | V20 | No | not found |
| MUIM_DragBegin | V11 | Yes | |
| MUIM_DragDrop | V11 | Yes | |
| MUIM_DragEvent | V20 | No | not found |
| MUIM_DragFinish | V11 | Yes | |
| MUIM_DragQuery | V11 | Yes | |
| MUIM_DragReport | V11 | Yes | |
| MUIM_Draw | V4 | Yes | |
| MUIM_DrawBackground | V11 | Yes | |
| MUIM_DrawBackgroundParent | V20 | Partial | Zune has `MUIM_DrawParentBackground` (own naming) instead |
| MUIM_GoActive | V8 | Yes | |
| MUIM_GoInactive | V8 | Yes | |
| MUIM_HandleEvent | V16 | Yes | |
| MUIM_HandleInput | V4 | Yes | |
| MUIM_Hide | V4 | Yes | |
| MUIM_Layout | V4 | Yes | |
| MUIM_Relayout | V22 | No | not found |
| MUIM_Setup | V4 | Yes | |
| MUIM_Show | V4 | Yes | |
| MUIM_Text | V20 | No | not found |
| MUIM_TextDim | V20 | No | not found |
| MUIM_UpdateConfig | V20 | No | not found |
| MUIM_WhichPointerType | V20 | No | not found |

Zune-only extensions:
- `MUIA_CustomBackfill`, `MUIM_CustomBackfill` — pluggable background fill hook
- `MUIA_ExportID`, `MUIA_FillArea`, `MUIA_FixHeight(Txt)`, `MUIA_FixWidth(Txt)` — layout helpers not in stock MUI5
- `MUIA_FramePhantomHoriz`, `MUIA_NestedDisabled` — Zune layout/disable extensions
- `MUIM_CreateFrameClippingRegion`, `MUIM_QueryFrameCharacteristics`, `MUIM_UpdateInnerSizes`, `MUIM_UnknownDropDestination`, `MUIM_DragQueryExtended`, `MUIM_FindAreaObject`, `MUIM_DrawBackgroundBuffered` — Zune-internal frame/DnD plumbing

## Application

Files: `application.c`, `application.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Application_Active | V4 | Yes | |
| MUIA_Application_Author | V4 | Yes | |
| MUIA_Application_Base | V4 | Yes | |
| MUIA_Application_Broker | V4 | Yes | |
| MUIA_Application_BrokerHook | V4 | Yes | |
| MUIA_Application_BrokerPort | V6 | Yes | |
| MUIA_Application_BrokerPri | V6 | Yes | |
| MUIA_Application_Commands | V4 | Yes | |
| MUIA_Application_Copyright | V4 | Yes | |
| MUIA_Application_Description | V4 | Yes | |
| MUIA_Application_DiskObject | V4 | Yes | |
| MUIA_Application_DoubleStart | V4 | Yes | |
| MUIA_Application_DropObject | V5 | Yes | |
| MUIA_Application_ForceQuit | V8 | Yes | |
| MUIA_Application_HelpFile | V8 | Yes | |
| MUIA_Application_Iconified | V4 | Yes | |
| MUIA_Application_IconifyTitle | V18 | No | not found |
| MUIA_Application_Menu | V4 (obsolete) | Yes | |
| MUIA_Application_MenuAction | V4 | Yes | |
| MUIA_Application_MenuHelp | V4 | Yes | |
| MUIA_Application_Menustrip | V8 | Yes | |
| MUIA_Application_RexxHook | V7 | Yes | |
| MUIA_Application_RexxMsg | V4 | Yes | |
| MUIA_Application_RexxString | V4 | Yes | |
| MUIA_Application_SingleTask | V4 | Yes | |
| MUIA_Application_Sleep | V4 | Yes | |
| MUIA_Application_Title | V4 | Yes | |
| MUIA_Application_UseCommodities | V10 | Yes | |
| MUIA_Application_UsedClasses | V20 | Yes | |
| MUIA_Application_UseRexx | V10 | Yes | |
| MUIA_Application_UseScreenNotify | V20 | No | not found |
| MUIA_Application_Version | V4 | Yes | |
| MUIA_Application_Window | V4 | Yes | |
| MUIA_Application_WindowList | V13 | Yes | |
| MUIM_Application_AboutMUI | V14 | Yes | |
| MUIM_Application_AddInputHandler | V11 | Yes | |
| MUIM_Application_BuildSettingsPanel | V20 | No | not found |
| MUIM_Application_CheckRefresh | V11 | Yes | |
| MUIM_Application_DefaultConfigItem | V20 | No | not found |
| MUIM_Application_Execute | V20 | Yes | |
| MUIM_Application_GetMenuCheck | V4 (obsolete) | Yes | |
| MUIM_Application_GetMenuState | V4 (obsolete) | Yes | |
| MUIM_Application_Input | V4 (obsolete) | Yes | |
| MUIM_Application_InputBuffered | V4 | Yes | |
| MUIM_Application_Load | V4 | Yes | |
| MUIM_Application_NewInput | V11 | Yes | |
| MUIM_Application_OpenConfigWindow | V11 | Yes | |
| MUIM_Application_PushMethod | V4 | Yes | |
| MUIM_Application_RemInputHandler | V11 | Yes | |
| MUIM_Application_ReturnID | V4 | Yes | |
| MUIM_Application_Run | V20 | No | not found |
| MUIM_Application_Save | V4 | Yes | |
| MUIM_Application_SetConfigItem | V11 | Yes | |
| MUIM_Application_SetMenuCheck | V4 (obsolete) | Yes | |
| MUIM_Application_SetMenuState | V4 (obsolete) | Yes | |
| MUIM_Application_ShowHelp | V4 | Yes | |
| MUIM_Application_UnpushMethod | V20 | Yes | |

Zune-only extensions:
- `MUIA_Application_Configdata`, `MUIA_Application_CopyWinPosToApp`, `MUIA_Application_GetWinPos(Addr/Size)`, `MUIA_Application_SetWinPos`, `MUIA_Application_SearchWinId` — window-position persistence helpers
- `MUIA_Application_Version_Date`, `MUIA_Application_Version_Extra`, `MUIA_Application_Version_Number` — parsed version sub-fields
- `MUIM_Application_Iconify`, `MUIM_Application_OpenWindows`, `MUIM_Application_SetConfigdata`, `MUIM_Application_UpdateMenus` — Zune-specific helpers
- `MUIM_Configdata_Load/Save/SetString`, `MUIM_Dataspace_ReadIFF/WriteIFF` — Zune config subsystem

## Window

Files: `window.c`, `window.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Window_Activate | V4 | Yes | |
| MUIA_Window_ActiveObject | V4 | Yes | |
| MUIA_Window_AltHeight | V4 | Yes | |
| MUIA_Window_AltLeftEdge | V4 | Yes | |
| MUIA_Window_AltTopEdge | V4 | Yes | |
| MUIA_Window_AltWidth | V4 | Yes | |
| MUIA_Window_AppWindow | V5 | Yes | |
| MUIA_Window_Backdrop | V4 | Yes | |
| MUIA_Window_Borderless | V4 | Yes | |
| MUIA_Window_CloseGadget | V4 | Yes | |
| MUIA_Window_CloseRequest | V4 | Yes | |
| MUIA_Window_DefaultObject | V4 | Yes | |
| MUIA_Window_DepthGadget | V4 | Yes | |
| MUIA_Window_DisableKeys | V15 | Yes | |
| MUIA_Window_DragBar | V4 | Yes | |
| MUIA_Window_DrawInfo | V4 | No | not found |
| MUIA_Window_FancyDrawing | V8 (obsolete) | No | not found |
| MUIA_Window_Height | V4 | Yes | |
| MUIA_Window_ID | V4 | Yes | |
| MUIA_Window_InputEvent | V4 | Yes | |
| MUIA_Window_IsSubWindow | V4 | Yes | |
| MUIA_Window_LeftEdge | V4 | Yes | |
| MUIA_Window_Menu | V4 (obsolete) | No | not found |
| MUIA_Window_MenuAction | V8 | Yes | |
| MUIA_Window_Menustrip | V8 | Yes | |
| MUIA_Window_MouseObject | V10 | No | not found |
| MUIA_Window_NeedsMouseObject | V10 (obsolete) | No | not found |
| MUIA_Window_NoMenus | V4 | Yes | |
| MUIA_Window_Opacity | V20 | No | not found (AmigaOS4-only anyway) |
| MUIA_Window_Open | V4 | Yes | |
| MUIA_Window_PublicScreen | V6 | Yes | |
| MUIA_Window_RefWindow | V4 | Yes | |
| MUIA_Window_RootObject | V4 | Yes | |
| MUIA_Window_Screen | V4 | Yes | |
| MUIA_Window_ScreenTitle | V5 | Yes | |
| MUIA_Window_SizeGadget | V4 | Yes | |
| MUIA_Window_SizeRight | V4 | Yes | |
| MUIA_Window_Sleep | V4 | Yes | |
| MUIA_Window_Title | V4 | Yes | |
| MUIA_Window_TopEdge | V4 | Yes | |
| MUIA_Window_UseBottomBorderScroller | V13 | Yes | |
| MUIA_Window_UseLeftBorderScroller | V13 | No | not found (only Bottom/Right present) |
| MUIA_Window_UseRightBorderScroller | V13 | Yes | |
| MUIA_Window_Width | V4 | Yes | |
| MUIA_Window_Window | V4 | Yes | |
| MUIM_Window_AddEventHandler | V16 | Yes | |
| MUIM_Window_Cleanup | V18 | Yes | |
| MUIM_Window_GetMenuCheck | V4 (obsolete) | Yes | |
| MUIM_Window_GetMenuState | V4 (obsolete) | Yes | |
| MUIM_Window_RemEventHandler | V16 | Yes | |
| MUIM_Window_ScreenToBack | V4 | Yes | |
| MUIM_Window_ScreenToFront | V4 | Yes | |
| MUIM_Window_SetCycleChain | V4 (obsolete) | No | not found |
| MUIM_Window_SetMenuCheck | V4 (obsolete) | Yes | |
| MUIM_Window_SetMenuState | V4 (obsolete) | Yes | |
| MUIM_Window_Setup | V18 | Yes | |
| MUIM_Window_Snapshot | V11 | Yes | |
| MUIM_Window_ToBack | V4 | Yes | |
| MUIM_Window_ToFront | V4 | Yes | |

Zune-only extensions:
- `MUIA_Window_CloseGadget`/`ZoomGadget`/`EraseArea`/`ToolBox` group — `MUIA_Window_ZoomGadget`, `MUIA_Window_EraseArea`, `MUIA_Window_ToolBox` are Zune additions beyond the wiki list
- `MUIM_Window_ActionIconify`, `MUIM_Window_AllocGadgetID`, `MUIM_Window_FreeGadgetID`, `MUIM_Window_DragObject`, `MUIM_Window_DrawBackground`, `MUIM_Window_RecalcDisplay`, `MUIM_Window_Refresh`, `MUIM_Window_UpdateMenu`, `MUIM_Window_AddControlCharHandler`, `MUIM_Window_RemControlCharHandler` — Zune-internal window plumbing

## List

Files: `list.c`, `list.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_List_Active | V4 | Yes | |
| MUIA_List_AdjustHeight | V4 | Yes | |
| MUIA_List_AdjustWidth | V4 | Yes | |
| MUIA_List_AgainClick | V20 | No | not found |
| MUIA_List_AutoLineHeight | V20 | No | not found |
| MUIA_List_AutoVisible | V11 | Yes | |
| MUIA_List_ClickColumn | V7 | Partial | Zune exposes it as `MUIA_Listview_ClickColumn` on Listview instead |
| MUIA_List_ColumnOrder | V20 | No | not found |
| MUIA_List_CompareHook | V4 | Yes | |
| MUIA_List_ConstructHook | V4 | Yes | |
| MUIA_List_DefClickColumn | V7 | Partial | as `MUIA_Listview_DefClickColumn` |
| MUIA_List_DestructHook | V4 | Yes | |
| MUIA_List_DisplayHook | V4 | Yes | |
| MUIA_List_DoubleClick | V4 | Partial | as `MUIA_Listview_DoubleClick` |
| MUIA_List_DragSortable | V11 | Yes | |
| MUIA_List_DragType | V11 | Partial | as `MUIA_Listview_DragType` |
| MUIA_List_DropMark | V11 | Yes | |
| MUIA_List_Editable | V21 | No | not found |
| MUIA_List_Entries | V4 | Yes | |
| MUIA_List_First | V4 | Yes | |
| MUIA_List_Format | V4 | Yes | |
| MUIA_List_HideColumn | V21 | No | not found |
| MUIA_List_HScrollerVisibility | V20 | No | not found |
| MUIA_List_Input | V4 | Partial | as `MUIA_Listview_Input` |
| MUIA_List_InsertPosition | V9 | Yes | |
| MUIA_List_LineHeight | V20 | No | not found |
| MUIA_List_MaxColumns | V21 | No | not found |
| MUIA_List_MinLineHeight | V4 | Yes | |
| MUIA_List_MultiSelect | V7 | Partial | as `MUIA_Listview_MultiSelect` |
| MUIA_List_MultiTestHook | V4 | Yes | |
| MUIA_List_Pool | V13 | Yes | |
| MUIA_List_PoolPuddleSize | V13 | Yes | |
| MUIA_List_PoolThreshSize | V13 | Yes | |
| MUIA_List_Quiet | V4 | Yes | |
| MUIA_List_ScrollerPos | V10 | Partial | as `MUIA_Listview_ScrollerPos` |
| MUIA_List_SelectChange | V4 | Partial | as `MUIA_Listview_SelectChange` |
| MUIA_List_ShowColumn | V21 | No | not found |
| MUIA_List_ShowDropMarks | V11 | Yes | |
| MUIA_List_SortColumn | V21 | No | not found |
| MUIA_List_SourceArray | V4 | Yes | |
| MUIA_List_Stripes | V21 | No | not found |
| MUIA_List_Title | V6 | Yes | |
| MUIA_List_TitleArray | V21 | No | not found |
| MUIA_List_TitleClick | V20 | No | not found |
| MUIA_List_TopPixel | V4 | No | not found (Zune uses VertProp_First instead) |
| MUIA_List_TotalPixel | V4 | No | not found |
| MUIA_List_Visible | V4 | Yes | |
| MUIA_List_VisiblePixel | V4 | No | not found |
| MUIM_List_Clear | V4 | Yes | |
| MUIM_List_Compare | V20 | Yes | |
| MUIM_List_Construct | V20 | Yes | |
| MUIM_List_CreateEditObject | V21 | No | not found |
| MUIM_List_CreateImage | V11 | Yes | |
| MUIM_List_DeleteImage | V11 | Yes | |
| MUIM_List_Destruct | V20 | Yes | |
| MUIM_List_Display | V20 | Yes | |
| MUIM_List_Edit | V21 | No | not found |
| MUIM_List_EditDone | V21 | No | not found |
| MUIM_List_EndEdit | V22 | No | not found |
| MUIM_List_Exchange | V4 | Yes | |
| MUIM_List_GetEntry | V4 | Yes | |
| MUIM_List_Insert | V4 | Yes | |
| MUIM_List_InsertSingle | V7 | Yes | |
| MUIM_List_Jump | V4 | Yes | |
| MUIM_List_Move | V9 | Yes | |
| MUIM_List_NextSelected | V6 | Yes | |
| MUIM_List_QueryColumnWidth | V11 | No | not found |
| MUIM_List_Redraw | V4 | Yes | |
| MUIM_List_Remove | V4 | Yes | |
| MUIM_List_Select | V4 | Yes | |
| MUIM_List_Sort | V4 | Yes | |
| MUIM_List_SortEntries | V22 | No | not found |
| MUIM_List_TestPos | V11 | Yes | |

Zune-only extensions:
- `MUIA_List_ListArea`, `MUIA_List_VertProp_Entries/First/Visible` — internal scroller-prop mirrors
- `MUIA_ListDestructHook` — alias/duplicate of `MUIA_List_DestructHook`
- `MUIM_List_SelectChange`, `MUIM_List_Insertsingle` (lowercase-s duplicate, likely typo alias), `MUIM_KillNotifyObj`, `MUIM_NoNotifySet` — internal notify plumbing
- The Listview attributes (`MUIA_Listview_*`) are handled inside `list.c`'s dispatcher rather than a separate class file in this listing

## String

Files: `string.c`, `string.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_String_Accept | V4 | Yes | |
| MUIA_String_Acknowledge | V4 | Yes | |
| MUIA_String_AdvanceOnCR | V11 | Yes | |
| MUIA_String_AttachedList | V4 | Yes | |
| MUIA_String_BufferPos | V4 | Yes | |
| MUIA_String_Contents | V4 | Yes | |
| MUIA_String_DisplayPos | V4 | Yes | |
| MUIA_String_EditHook | V7 | Yes | |
| MUIA_String_Format | V4 | Yes | |
| MUIA_String_InactiveContents | V20 | No | not found |
| MUIA_String_Integer | V4 | Yes | |
| MUIA_String_Integer64 | V20 | No | not found |
| MUIA_String_LonelyEditHook | V11 | Yes | |
| MUIA_String_MaxLen | V4 | Yes | |
| MUIA_String_Placeholder | V21 | No | not found |
| MUIA_String_Reject | V4 | Yes | |
| MUIA_String_Secret | V4 | Yes | |

No MUIM_* methods documented on MUI5 wiki for String.

Zune-only extensions:
- `MUIA_String_Columns` — width-in-characters sizing hint
- `MUIA_String_NoInput`, `MUIA_String_SelectSize`, `MUIA_String_StayActive` — Zune editing-behavior extras
- `MUIM_String_ClearSelected`, `MUIM_String_FileNameStart`, `MUIM_String_Insert` — Zune-internal editing methods

## Text

Files: `text.c`, `text.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Text_Contents | V4 | Yes | |
| MUIA_Text_ControlChar | V20 | No | not found (Zune has `MUIA_Text_HiCharIdx` instead, different scheme) |
| MUIA_Text_Copy | V20 | No | not found |
| MUIA_Text_Data | V21 | No | not found |
| MUIA_Text_HiChar | V4 | Yes | |
| MUIA_Text_Marking | V20 | No | not found |
| MUIA_Text_PreParse | V4 | Yes | |
| MUIA_Text_SetMax | V4 | Yes | |
| MUIA_Text_SetMin | V4 | Yes | |
| MUIA_Text_SetVMax | V11 | Yes | |
| MUIA_Text_Shorten | V20 | No | not found |
| MUIA_Text_Shortened | V20 | No | not found |

No MUIM_* methods documented on MUI5 wiki for Text.

Zune-only extensions:
- `MUIA_Text_HiCharIdx` — index-based hot-key underline (alternative to `MUIA_Text_ControlChar`)

## Image

Files: `image.c`, `image.h`

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Image_BuiltinSpec | V21 | No | not found |
| MUIA_Image_CopySpec | V20 | No | not found |
| MUIA_Image_FontMatch | V4 | Yes | |
| MUIA_Image_FontMatchHeight | V4 | Yes | |
| MUIA_Image_FontMatchString | V20 | No | not found |
| MUIA_Image_FontMatchWidth | V4 | Yes | |
| MUIA_Image_FreeHoriz | V4 | Yes | |
| MUIA_Image_FreeVert | V4 | Yes | |
| MUIA_Image_OldImage | V4 | Yes | |
| MUIA_Image_Spec | V4 | Yes | |
| MUIA_Image_State | V4 | Yes | |

No MUIM_* methods documented on MUI5 wiki for Image.

Zune-only extensions:
- `MUIA_Image_Prop` — internal Prop-image linkage (scrollbar knob image use), not a stock MUI5 attribute

---

# Zune vs MUI5 — Class Comparison (Batch 3)

## Dirlist

Source: `dirlist.c`, `dirlist.h`, `dirlist_private.h`. Superclass: `MUIC_List`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Dirlist_AcceptPattern | V4 | Yes | OM_SET/OM_GET handled |
| MUIA_Dirlist_Directory | V4 | Yes | Triggers ReadDirectory on set |
| MUIA_Dirlist_DrawersOnly | V4 | Yes | |
| MUIA_Dirlist_ExAllType | V20 | No | ExAll data type not implemented |
| MUIA_Dirlist_FilesOnly | V4 | Yes | |
| MUIA_Dirlist_FilterDrawers | V4 | Yes | |
| MUIA_Dirlist_FilterHook | V4 | Yes | used in ReadDirectory via CallHookPkt |
| MUIA_Dirlist_MultiSelDirs | V6 | Partial | stored in data, not actually enforced in list logic |
| MUIA_Dirlist_NumBytes | V4 | Yes | ..g, LONG only (not 64-bit) |
| MUIA_Dirlist_NumBytes64 | V20 | No | no 64-bit counter |
| MUIA_Dirlist_NumDrawers | V4 | Yes | |
| MUIA_Dirlist_NumFiles | V4 | Yes | |
| MUIA_Dirlist_Path | V4 | Yes | computed on GET from active entry |
| MUIA_Dirlist_Pattern | V20 | No | not present (Accept/RejectPattern used instead) |
| MUIA_Dirlist_RejectIcons | V4 | Yes | |
| MUIA_Dirlist_RejectPattern | V4 | Yes | |
| MUIA_Dirlist_SortDirs | V4 | Partial | stored, no visible sort implementation in this file |
| MUIA_Dirlist_SortHighLow | V4 | Partial | stored only |
| MUIA_Dirlist_SortType | V4 | Partial | stored only, no actual sorting code here |
| MUIA_Dirlist_Status | V4 | Yes | drives read/invalidate logic |
| MUIM_Dirlist_Rename | V21 | No | not implemented |
| MUIM_Dirlist_ReRead | V4 | Yes | implemented, clears+rereads |
| MUIM_Dirlist_SetComment | V21 | No | not implemented |
| MUIM_Dirlist_SetProtection | V21 | No | not implemented |

- Zune-only: none beyond standard List inheritance; construct/destruct/display hooks are internal implementation detail, not public API.

## Listview

Source: `listview.c`, `listview.h`. Superclass: `MUIC_Group` (wraps a `MUIC_List` child).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Listview_AgainClick | V20 | No | not defined/handled |
| MUIA_Listview_ClickColumn | V7 | Yes | forwarded to/from List |
| MUIA_Listview_DefClickColumn | V7 | Yes | forwarded to List on OM_NEW; GET forwarded |
| MUIA_Listview_DoubleClick | V4 | Yes | GET-forwarded, redirect notify |
| MUIA_Listview_DragType | V11 | Yes | forwarded on OM_NEW and GET |
| MUIA_Listview_Input | V4 | Yes | forwarded to List on OM_NEW only (i..) |
| MUIA_Listview_List | V4 | Yes | stores child list object |
| MUIA_Listview_MultiSelect | V7 | Yes | forwarded to List on OM_NEW (i..) |
| MUIA_Listview_ScrollerPos | V10 | Yes | forwarded on OM_NEW (i..) |
| MUIA_Listview_SelectChange | V4 | Yes | GET-forwarded, redirect notify |
| (no MUI5-documented methods) | — | — | — |

- Zune-only: none found; class is a thin group wrapper redirecting many `MUIM_List_*` methods and notifications to the embedded List object.

## Radio

Source: `radio.c`, `radio.h`, `radio_private.h`. Superclass: `MUIC_Group`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Radio_Active | V4 | Yes | full ISG support, updates child image/text selection |
| MUIA_Radio_Entries | V4 | Yes | consumed only at OM_NEW (i..), builds child buttons |

- Zune-only: implements `MUIM_Export`/`MUIM_Import` (Notify.mui inherited methods) for dataspace persistence of `MUIA_Radio_Active` — standard MUI Notify methods, not Radio-specific extensions, but worth noting as concretely implemented here.

## Balance

Source: `balance.c`, `balance.h`, `balance_private.h`. Superclass: `MUIC_Area`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Balance_Quiet | V20 | No | parsed in OM_NEW switch but body empty — attribute accepted, has no effect |

- Zune-only: none. Note MUI5's `MUIA_ObjectID`-based weight persistence (2018R1) is generic Notify-level, unaffected by this class file.
- The `MUIB_Balance` namespace (Zune-private id base) is used for this attribute, but the id itself mirrors the real MUI tag value region; functionally it is a documented MUI5 attribute that Zune only stubs out.

## Family

Source: `family.c`, `family.h`. Superclass: `MUIC_Notify`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Family_Child | V8 | Yes | handled in OM_NEW (also accepts MUIA_Group_Child alias) |
| MUIA_Family_ChildCount | V20 | Yes | OM_GET counts children |
| MUIA_Family_List | V8 | Yes | OM_GET returns internal list |
| MUIM_Family_AddHead | V8 | Yes | |
| MUIM_Family_AddTail | V8 | Yes | also aliased to OM_ADDMEMBER |
| MUIM_Family_DoChildMethods | V20 | No | not implemented |
| MUIM_Family_GetChild | V20 | Yes | supports First/Last/Next/Previous/index |
| MUIM_Family_Insert | V8 | Yes | |
| MUIM_Family_Remove | V8 | Yes | also aliased to OM_REMMEMBER |
| MUIM_Family_Reorder | V21 | No | not implemented |
| MUIM_Family_Sort | V8 | Yes | rebuilds list from array |
| MUIM_Family_Transfer | V8 | Yes | |

- Zune-only: exposes `MUIM_FindUData`, `MUIM_GetUData`, `MUIM_SetUData`, `MUIM_SetUDataOnce` implementations here (these are standard MUI Notify-class methods, implemented recursively over family children — not Family-specific extensions, but concretely implemented in this file).

## Register

Source: `register.c`, `register.h`. Superclass: `MUIC_Group`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Register_Frame | V7 | Yes | stored/returned; MUI5 marks it obsolete but Zune still honors it (GetTagData at NEW) |
| MUIA_Register_Titles | V7 | Yes | i.g in Zune (drives tab count/labels); MUI5 says ISG |
| MUIV_Register_Titles_UData | V7 (value) | No | special title-array sentinel values not supported |
| MUIV_Register_Titles_Frame | V7 (value) | No | not supported |
| (no MUI5-documented methods) | — | — | — |

- Zune-only: `MUIA_Register_Columns` (`MUIB_Register`-namespaced, tagged "Zune V1") — multi-column/multi-row tab layout, not part of real MUI5.

## Panel

Source: `panel.c`, `panel.h`, `panel_private.h`. Superclass: `MUIC_Group`. Also defines helper classes `DragHandle.mui` and `PanelTitle.mui` in the same file.

**Important:** MUI5's real `Panel.mui` is a completely different, unrelated class — an abstract base for ASL-like selector dialogs (superclass of Filepanel/Fontpanel/Screenmodepanel) with a single method `MUIM_Panel_Run`. AROS/Zune's `Panel.mui` here is an unrelated, custom collapsible-container-with-title widget. Comparison to real MUI5 Panel is therefore mostly N/A; table below documents the real MUI5 API for completeness, all marked "No" since Zune's class doesn't implement the real Panel semantics at all.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIM_Panel_Run | V21 | No | Zune Panel has no such method; different class entirely |

Zune-only `Panel.mui` API (AROS-specific, no MUI5 equivalent):
- MUIA_Panel_Padding, MUIA_Panel_Title, MUIA_Panel_TitlePosition, MUIA_Panel_TitleTextPosition, MUIA_Panel_TitleVertical, MUIA_Panel_Collapsible, MUIA_Panel_Collapsed, MUIA_Panel_DrawSeparator, MUIA_Panel_TitleClickedHook, MUIA_Panel_Draggable, MUIA_Panel_DrawStateIndicator — all implemented (OM_SET/OM_GET) in `panel.c`.
- Helper class `PanelTitle.mui`: MUIA_PanelTitle_Text/Position/TextPosition/Vertical/Collapsible/Collapsed/ShowSeparator/ClickHook/DrawStateIndicator, method MUIM_PanelTitle_Toggle — fully implemented.
- Helper class `DragHandle.mui`: MUIA_DragHandle_Vertical — implemented.

## PanelGroup

Source: `panelgroup.c`, `panelgroup.h`, `panelgroup_private.h`. Superclass: `MUIC_Group`.

**Not a MUI5 class.** No `MUI_PanelGroup` wiki page exists; this is an AROS/Zune-specific container for managing multiple `Panel.mui` (Zune's custom Panel) children, with collapse/expand and drag-reorder support. All items below are Zune-only extensions.

- MUIA_PanelGroup_AllowMultiple — implemented (OM_NEW/SET/GET)
- MUIA_PanelGroup_ExpandedPanel — implemented
- MUIA_PanelGroup_DragReordering — implemented
- MUIA_PanelGroup_CollapseAll — write-only trigger, implemented
- MUIA_PanelGroup_ExpandAll — write-only trigger, implemented
- MUIM_PanelGroup_CollapsePanel — implemented
- MUIM_PanelGroup_ExpandPanel — implemented
- MUIM_PanelGroup_TogglePanel — implemented
- MUIM_PanelGroup_GetPanelState — implemented
- MUIM_PanelGroup_ScanPanels — implemented
- MUIM_PanelGroup_AddPanel / MUIM_PanelGroup_RemovePanel — internal tracking methods, implemented
- MUIM_DragQuery / MUIM_DragReport / MUIM_DragDrop / MUIM_DragFinish — implemented (drag-reorder support)
- MUIM_Draw — overridden to render drop-position indicator line

---

# Zune vs MUI5 Comparison — Batch 6

## Scrollbar

Superclass: Group.mui. Combines a Prop gadget and two arrow buttons.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Scrollbar_Type | V11 | Partial | Handled in OM_NEW/Setup; `MUIV_Scrollbar_Type_None` value not defined in Zune header (only Default/Bottom/Top/Sym) |
| MUIA_Scrollbar_IncDecSize | V20 | Yes | ISG, get/set implemented, drives arrow-button notify hooks |

- No Zune-only extensions found beyond the above.

## Scrollgroup

Superclass: Group.mui. Wraps a Virtgroup with auto scrollbars. No MUI5-documented methods.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Scrollgroup_Contents | V4 | Yes | I.G, stored and returned via OM_GET |
| MUIA_Scrollgroup_FreeVert | V9 | No | Defined in .h but never read in .c (no OM_NEW/SET handling) |
| MUIA_Scrollgroup_FreeHoriz | V9 | No | Defined in .h but never read in .c |
| MUIA_Scrollgroup_UseWinBorder | V13 | Yes | Read in OM_NEW, drives Prop_UseWinBorder tags on bars |
| MUIA_Scrollgroup_HorizBar | V16 | Yes | ..G, returns internal horiz bar object |
| MUIA_Scrollgroup_VertBar | V16 | Yes | ..G, returns internal vert bar object |
| MUIA_Scrollgroup_AutoBars | V20 | No | Not present in .c at all; bars are always auto-shown via layout hook, not user-toggleable |
| MUIA_Scrollgroup_NoHorizBar | V20 | No | Not implemented |
| MUIA_Scrollgroup_NoVertBar | V20 | No | Not implemented |

- No Zune-only extensions found.

## Scrollbutton

No MUI5 wiki page exists (confirmed via HTTP redirect to wiki root) — this is a Zune/AROS-specific internal helper class (the little square button at the scrollbar corner), not part of MUI5's public API.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Scrollbutton_NewPosition | n/a (Zune) | Yes | --G, updated on drag, triggers notify |
| MUIA_Scrollbutton_Horiz | n/a (Zune) | Yes | -SG, sets drag origin cx |
| MUIA_Scrollbutton_Vert | n/a (Zune) | Yes | -SG, sets drag origin cy |
| MUIA_Scrollbutton_HorizProp | n/a (Zune) | Partial | Getter exists but bugged: returns `data->horiz_prop` twice (Vert getter returns horiz_prop instead of vert_prop) |
| MUIA_Scrollbutton_VertProp | n/a (Zune) | Partial | See above bug — never actually returns vert_prop; field also never set anywhere (dead) |

- Entire class is a Zune-only extension (all attributes AROS/Zune-specific, no MUI5 equivalent).

## Virtgroup

Superclass: Group.mui.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Virtgroup_Left | V6 | No | Handled entirely by Group superclass (MUIA_Group_Virtual); Virtgroup.c itself has no OM_SET/GET |
| MUIA_Virtgroup_Top | V6 | No | Same — no handling in virtgroup.c, relies on Group class |
| MUIA_Virtgroup_Width | V6 | No | Not handled in virtgroup.c |
| MUIA_Virtgroup_Height | V6 | No | Not handled in virtgroup.c |
| MUIA_Virtgroup_Input | V11 | No | Defined in header but no dispatch code in virtgroup.c |
| MUIA_Virtgroup_TryFit | V20 | No | Not defined in Zune header at all |

- Zune-only: `MUIA_Virtgroup_MinWidth`, `MUIA_Virtgroup_MinHeight` (marked PRIV in header, used internally by scrollgroup.c layout hook).
- Note: Virtgroup.c dispatcher only implements OM_NEW (sets MUIA_Group_Virtual TRUE and forwards); all real attribute logic lives in group.c's virtual-group support, so "In Zune?" above reflects this specific file, though the attributes likely work via the Group superclass.

## Rectangle

Superclass: Area.mui.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Rectangle_BarTitle | V11 | Yes | I.G, stored/drawn via ztext, drawn as group-title style bar |
| MUIA_Rectangle_HBar | V7 | Yes | I.G, sets internal Type, drawn as horizontal bar |
| MUIA_Rectangle_VBar | V7 | Yes | I.G, sets internal Type, drawn as vertical bar |

- No Zune-only extensions found.

## Floattext

Superclass: List.mui.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Floattext_Text | V4 | Yes | ISG, full get/set, triggers re-layout via SetText() |
| MUIA_Floattext_Justify | V4 | Yes | ISG, full get/set |
| MUIA_Floattext_SkipChars | V4 | Partial | Settable (I.. only per MUI5 docs, but Zune allows S too); no getter case in OM_GET |
| MUIA_Floattext_TabSize | V4 | Partial | Settable; no getter case in OM_GET |
| MUIA_Floattext_KeepStyles | V20 | No | Not defined in header, not implemented |
| MUIM_Floattext_Append | V20 | Yes | Implemented, appends and re-lays-out text |

- No Zune-only extensions found.

## Crawling

No MUI5 wiki page exists (confirmed via HTTP redirect to wiki root). `MUIC_Crawling` is defined as `"Crawling.mcc"` — this is a third-party/Zune MCC-style class (auto-scrolling virtual group, e.g. for credits), not part of core MUI5.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| (none documented — class doesn't exist in MUI5) | n/a | n/a | Entirely AROS/Zune addition, subclass of Virtgroup |

- Zune-only: no public attributes defined; behavior (auto-scroll tick via IDCMP_INTUITICKS, advancing MUIA_Virtgroup_Top) is entirely internal/private (`crawling_private.h`), no public MUIA_Crawling_* attributes exposed.

## Colorfield

Superclass: Area.mui.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Colorfield_Red | V4 | Yes | ISG, full get/set, updates pen live if screen open |
| MUIA_Colorfield_Green | V4 | Yes | ISG, full get/set |
| MUIA_Colorfield_Blue | V4 | Yes | ISG, full get/set |
| MUIA_Colorfield_RGB | V4 | Yes | ISG, array get/set, syncs individual R/G/B tags for notification |
| MUIA_Colorfield_Pen | V4 | Yes | Zune docs note MUI5 docs incorrectly say get-only; Zune implements ISG (fixed pen support), with pen release/reallocation logic |

- No Zune-only extensions found; implementation includes extra internal pen-allocation bookkeeping (FLAG_FIXED_PEN/FLAG_PEN_ALLOCATED/FLAG_NO_PEN) not exposed as public API.

---

# Zune vs MUI5 — Batch 2: cycle, slider, prop, scale, gauge, numeric, numericbutton, coloradjust

## Cycle

Superclass: Group.mui. Files: `cycle.c`, `cycle.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Cycle_Active | V4 | Yes | OM_SET/OM_GET handled; MUIV_Cycle_Active_Next/Prev supported |
| MUIA_Cycle_Entries | V4 | Yes | OM_NEW/OM_SET handled, rebuilds page children |

- No Zune-only MUIA/MUIM extensions found (popup-menu behavior, keyboard nav, Export/Import are internal implementation, not public API additions).

## Slider

Superclass: Numeric.mui. Files: `slider.c`, `slider.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Slider_Horiz | V11 | Yes | OM_SET/OM_GET, triggers knob recalc + redraw |
| MUIA_Slider_Quiet | V6 | Yes | OM_NEW only (i..); suppresses value text |
| MUIA_Slider_Level (obsolete) | V4 | Yes | Alias of MUIA_Numeric_Value (identical tag ID), handled via Numeric superclass |
| MUIA_Slider_Max (obsolete) | V4 | Yes | Alias of MUIA_Numeric_Max |
| MUIA_Slider_Min (obsolete) | V4 | Yes | Alias of MUIA_Numeric_Min |
| MUIA_Slider_Reverse (obsolete) | V4 | Yes | Alias of MUIA_Numeric_Reverse |

- No Zune-only extensions found.

## Prop

Superclass: Area.mui. Files: `prop.c`, `prop.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Prop_Entries | V4 | Yes | OM_NEW/SET/GET, drives PGA_Total |
| MUIA_Prop_First | V4 | Yes | OM_NEW/SET/GET, drives PGA_Top, clamped ≥0 |
| MUIA_Prop_Horiz | V4 | Yes | OM_NEW only (i.g per MUI5, Zune reads at OM_NEW) |
| MUIA_Prop_Slider | V4 | Partial | Tag recognized but no-op (obsolete in MUI5 too) |
| MUIA_Prop_UseWinBorder | V13 | Yes | OM_NEW; wires prop object to window border scrollbars |
| MUIA_Prop_Visible | V4 | Yes | OM_NEW/SET/GET, drives PGA_Visible |
| MUIM_Prop_Increase | V16 | Yes | Implemented, respects DeltaFactor |
| MUIM_Prop_Decrease | V16 | Yes | Implemented, respects DeltaFactor, clamps at 0 |

- Zune-only/private extensions:
  - `MUIA_Prop_OnlyTrigger` (PRIV, .s.) — internal, suppresses gadget refresh
  - `MUIA_Prop_Release` (PRIV, ..g) — OM_GET hardcoded to 0, not a real tracked value
  - `MUIA_Prop_DeltaFactor` — present in header as "MUI: V4" but not on fetched wiki page; implemented (isg speed multiplier for Increase/Decrease)
  - `MUIA_Prop_DoSmooth` — declared in header ("MUI: V4") but never read/handled anywhere in prop.c (dead attribute)

## Scale

Superclass: Area.mui. Files: `scale.c`, `scale.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Scale_Horiz | V4 | Yes | OM_NEW/SET/GET; vertical drawing is a no-op stub, matching MUI5's own documented limitation ("only horizontal implemented") |

- No Zune-only extensions found.

## Gauge

Superclass: Area.mui. Files: `gauge.c`, `gauge.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Gauge_Current | V4 | Yes | OM_NEW/SET/GET, clamped to divide/max, triggers redraw |
| MUIA_Gauge_Divide | V4 | Yes | OM_NEW/SET/GET |
| MUIA_Gauge_Horiz | V4 | Yes | OM_NEW only (i..), matches spec |
| MUIA_Gauge_InfoRate | V4 | No | Not defined or handled anywhere in gauge.c/.h |
| MUIA_Gauge_InfoText | V7 | Yes | OM_NEW/SET/GET, printf-style with current value |
| MUIA_Gauge_Max | V4 | Yes | OM_NEW/SET/GET, default 100 |

- Zune-only extension:
  - `MUIA_Gauge_DupInfoText` (ZUNE V1, i..) — duplicates/frees the InfoText string instead of just storing the pointer

## Numeric

Superclass: Area.mui. Files: `numeric.c`, `numeric.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Numeric_CheckAllSizes | V11 | Yes | OM_NEW/SET/GET (flag only; used by subclasses like slider) |
| MUIA_Numeric_Default | V11 | Yes | OM_NEW/SET/GET |
| MUIA_Numeric_Format | V11 | Yes | OM_NEW/SET/GET, used by Stringify |
| MUIA_Numeric_Max | V11 | Yes | OM_NEW/SET/GET, clamps value |
| MUIA_Numeric_Min | V11 | Yes | OM_NEW/SET/GET, clamps value |
| MUIA_Numeric_Reverse | V11 | Yes | OM_NEW/SET/GET, affects key handling |
| MUIA_Numeric_RevLeftRight | V11 | Yes | OM_NEW/SET/GET |
| MUIA_Numeric_RevUpDown | V11 | Yes | OM_NEW/SET/GET |
| MUIA_Numeric_Value | V11 | Yes | OM_NEW/SET/GET, clamped, triggers redraw |
| MUIM_Numeric_Decrease | V11 | Yes | Implemented |
| MUIM_Numeric_Increase | V11 | Yes | Implemented |
| MUIM_Numeric_ScaleToValue | V11 | Yes | Implemented, honors Reverse |
| MUIM_Numeric_SetDefault | V11 | Yes | Implemented |
| MUIM_Numeric_Stringify | V11 | Yes | Implemented via snprintf |
| MUIM_Numeric_ValueToScale | V11 | Yes | Implemented, honors Reverse |

- Zune-only extension:
  - `MUIM_Numeric_ValueToScaleExt` — variant of ValueToScale taking an explicit `value` param instead of using the object's current value

## Numericbutton

Superclass: Numeric.mui. Files: `numericbutton.c`, `numericbutton.h`.

MUI5 wiki page documents no class-specific attributes/methods — "simply use Numeric class options for this one." Zune's implementation matches: no MUIA_Numericbutton_*/MUIM_Numericbutton_* are defined in numericbutton.h; the class only overrides Numeric behavior (popup slider-style knob widget) internally.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| (none documented) | — | — | Class relies entirely on inherited Numeric.mui API |

- No Zune-only public attributes/methods found (all data in `Numericbutton_DATA` is private popup/rendering state).

## Coloradjust

Superclass: Group.mui. Files: `coloradjust.c`, `coloradjust.h`.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Coloradjust_Red | V4 | Yes | OM_NEW/SET/GET, drives R slider/wheel |
| MUIA_Coloradjust_Green | V4 | Yes | OM_NEW/SET/GET |
| MUIA_Coloradjust_Blue | V4 | Yes | OM_NEW/SET/GET |
| MUIA_Coloradjust_RGB | V4 | Yes | OM_NEW/SET/GET, pointer to 3 ULONGs |
| MUIA_Coloradjust_ModeID | V4 | No | Not defined or handled anywhere in coloradjust.c/.h |

- No Zune-only extensions found. Internal colorwheel/gradientslider BOOPSI sub-gadgets and hooks are private implementation detail, not public API.

---

# Zune vs MUI5 — Batch 4: Image classes (image, imagedisplay, imageadjust, bitmap, dtpic, pixmap, chunkyimage, bodychunk)

## Image

Source: `image.c` / `image.h`. Superclass: Area.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Image (200 OK)

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Image_BuiltinSpec | V21 | No | not defined in Zune header at all |
| MUIA_Image_CopySpec | V20 | No | not defined |
| MUIA_Image_FontMatch | V4 | Yes | OM_NEW only; sets both width+height match flags |
| MUIA_Image_FontMatchHeight | V4 | Yes | OM_NEW only, no OM_SET/GET |
| MUIA_Image_FontMatchWidth | V4 | Yes | OM_NEW only, no OM_SET/GET |
| MUIA_Image_FontMatchString | V20 | No | not defined |
| MUIA_Image_FreeHoriz | V4 | Yes | OM_NEW only |
| MUIA_Image_FreeVert | V4 | Yes | OM_NEW only |
| MUIA_Image_OldImage | V4 | Yes | OM_NEW only, used in AskMinMax/Draw fallback |
| MUIA_Image_Spec | V4 | Yes | full OM_NEW/SET/GET support |
| MUIA_Image_State | V4 | Yes | OM_NEW/SET/GET; drives selected/normal/inactive draw state |

- Zune-only: `MUIA_Image_Prop` — private/internal tag used to render prop-gadget arrow images (marked PRIV in header, not for app use).

## Imagedisplay

Source: `imagedisplay.c` / `imagedisplay.h` / `imagedisplay_private.h`. Superclass: Area.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Imagedisplay — page does not exist (redirects to wiki home); undocumented MUI class per header comments (real MUIB_MUI IDs, "MUI: V11").

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Imagedisplay_Spec | V11 (undoc) | Yes | full OM_NEW/SET/GET support |
| MUIA_Imagedisplay_UseDefSize | V11 (undoc) | Yes | OM_NEW only, inverts FREEHORIZ/FREEVERT flags |
| MUIM_DragQuery | — | Yes | Zune adds drag/drop acceptance for image/pen specs |
| MUIM_DragDrop | — | Yes | Zune adds drop handling, converts pen spec to image spec |

- Zune-only: `MUIA_Imagedisplay_FreeHoriz`, `MUIA_Imagedisplay_FreeVert` — explicitly marked "Zune 20030323" extensions (default TRUE), control whether image rescales independently of default-size centering behavior; not part of real MUI.

## Imageadjust

Source: `imageadjust.c` / `imageadjust.h` / `imageadjust_private.h`. Superclass: Register.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Imageadjust — page does not exist (redirects to wiki home); undocumented MUI class (header notes "MUI: V11" / "MUI: ???").

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Imageadjust_Type | V11 (undoc) | Yes | OM_NEW only (drives page layout: All/Image/Background/Pen) |
| MUIA_Imageadjust_Spec | ??? (undoc) | Yes | full OM_NEW(via SetImagespec)/SET/GET, builds pattern/vector/color/external/bitmap/gradient spec strings |
| MUIM_Imageadjust_ReadExternal | — (private) | Yes | private method, populates external image list on page activation |

- Zune-only: `MUIA_Imageadjust_Originator` — Zune extension (Object *) used to auto-close a popimage window on double-click selection.
- Zune UI is considerably richer than doc suggests: implements pattern grid, vector grid, color adjust, external file browser, bitmap file picker, and gradient editor pages — all internal, not separately documented attributes.

## Bitmap

Source: `bitmap.c` / `bitmap.h`. Superclass: Area.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Bitmap (200 OK)

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Bitmap_Alpha | V20 | Yes | OM_NEW/SET/GET stored; MUIM_Draw has `use_alpha` path but blit is a TODO stub (not implemented) |
| MUIA_Bitmap_Bitmap | V8 | Yes | full support; SET ignored once remapped_bm exists |
| MUIA_Bitmap_Height | V8 | Yes | full support |
| MUIA_Bitmap_MappingTable | V8 | Yes | full support, used in remap_bitmap() |
| MUIA_Bitmap_Precision | V11 | Yes | full support |
| MUIA_Bitmap_RemappedBitmap | V11 | Yes | GET only, as documented (read-only) |
| MUIA_Bitmap_SourceColors | V8 | Yes | full support |
| MUIA_Bitmap_Transparent | V8 | Yes | full support, builds mask in remap_bitmap() |
| MUIA_Bitmap_UseFriend | V11 | Yes | OM_NEW only (no OM_SET), used in remap_bitmap() |
| MUIA_Bitmap_Width | V8 | Yes | full support |

- No Zune-only extensions found beyond the alpha blit being a stub.

## Dtpic

Source: `dtpic.c` / `dtpic.h` / `dtpic_private.h`. Superclass: Area.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Dtpic (200 OK)

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Dtpic_Name | V18 | Yes | full OM_NEW/SET/GET, triggers datatype reload on change |
| MUIA_Dtpic_Alpha | V20 | Yes | full support; drives alpha compositing in Draw |
| MUIA_Dtpic_Fade | V20 | Yes | full support; fade timing via IDCMP_INTUITICKS |
| MUIA_Dtpic_DarkenSelState | V20 | Yes | OM_NEW/GET only (no OM_SET case), drives selected-state darken |
| MUIA_Dtpic_LightenOnMouse | V20 | Yes | OM_NEW/GET only (no OM_SET case), drives mouse-hover lighten |

- No Zune-only attributes; implementation adds internal animation state-machine (state_offset fade-step, cached ARGB background compositing) as pure implementation detail, not exposed as new attributes.

## Pixmap

Source: `pixmap.c` / `pixmap.h` / `pixmap_private.h`. Superclass: Area.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Pixmap (200 OK)

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Pixmap_Alpha | V20 | Yes | full support |
| MUIA_Pixmap_CLUT | V20 | Yes | full support |
| MUIA_Pixmap_CLUTSize | V20 | No | not defined; Zune hardcodes 256-entry palette |
| MUIA_Pixmap_CompressedSize | V20 | Yes | full support |
| MUIA_Pixmap_Compression | V20 | Partial | RLE + BZip2 implemented; MUI5's Z/LZMA modes not defined/supported |
| MUIA_Pixmap_Data | V20 | Yes | full support |
| MUIA_Pixmap_Format | V20 | Yes | full support (CLUT8/RGB24/ARGB32) |
| MUIA_Pixmap_Height | V20 | Yes | full support |
| MUIA_Pixmap_TransparencyThreshold | V20 | No | not defined; dithering always treats alpha>=0x80 as opaque (hardcoded) |
| MUIA_Pixmap_UncompressedData | V20 | Yes | GET only, decompresses on demand as documented |
| MUIA_Pixmap_Width | V20 | Yes | full support |
| MUIM_Pixmap_DrawSection | V20 | Yes | implemented, private method |

- Zune-only: `MUIA_LeftEdge`/`MUIA_TopEdge` handling in OM_NEW + custom MUIM_Layout override for offset positioning (uses standard MUI attribute IDs but Pixmap-specific layout logic, not in MUI5 Pixmap docs).

## ChunkyImage

Source: `chunkyimage.c` / `chunkyimage.h`. Superclass: Bitmap (Zune-specific class, `MUIB_ZUNE` namespace).
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_ChunkyImage — page does not exist (redirects to wiki home). This is an AROS/Zune-only class, not part of real MUI5.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_ChunkyImage_Pixels | n/a (Zune-only) | Yes | full OM_NEW/SET/GET |
| MUIA_ChunkyImage_Palette | n/a (Zune-only) | Yes | full support |
| MUIA_ChunkyImage_NumColors | n/a (Zune-only) | Yes | full support |
| MUIA_ChunkyImage_Modulo | n/a (Zune-only) | Yes | full support, defaults to width |

- Entire class is a Zune/AROS-specific extension (converts chunky pixel array to a BitMap and feeds parent Bitmap class); no MUI5 equivalent exists.

## Bodychunk

Source: `bodychunk.c` / `bodychunk.h`. Superclass: Bitmap.
Wiki: https://github.com/amiga-mui/muidev/wiki/MUI_Bodychunk (200 OK)

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Bodychunk_Body | V8 | Yes | full OM_NEW/SET/GET |
| MUIA_Bodychunk_Compression | V8 | Yes | full support; only ByteRun1 (0/1) handled, matches doc |
| MUIA_Bodychunk_Depth | V8 | Yes | full support |
| MUIA_Bodychunk_Masking | V8 | Yes | full support (mask plane accounted for in bpl calc) |

- No Zune-only extensions; also relies on inherited `MUIA_Bitmap_Width`/`MUIA_Bitmap_Height` from the Bitmap superclass, as MUI5 intends.

---

# Zune vs MUI5 — Batch 5: popstring, popobject, popasl, poplist, popscreen, poppen, popframe, popimage

## popstring

Superclass: Group.mui. Base class for popup objects (string/text + button that opens a popup window).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Popstring_Button | V7 | Yes | OM_NEW only (I.G); set at construction, no OM_GET |
| MUIA_Popstring_String | V7 | Yes | OM_NEW + OM_GET |
| MUIA_Popstring_OpenHook | V7 | Yes | OM_NEW + OM_SET |
| MUIA_Popstring_CloseHook | V7 | Yes | OM_NEW + OM_SET |
| MUIA_Popstring_Toggle | V7 | Yes | OM_NEW + OM_SET |
| MUIM_Popstring_Open | V7 | Yes | Full dispatch handling incl. toggle logic |
| MUIM_Popstring_Close | V7 | Yes | Full dispatch handling |

- Zune-only: internal MUIM_HandleEvent for MUIKEY_POPUP (RAWKEY handling to trigger open), not a documented extension, just internal plumbing.

## popobject

Superclass: Popstring.mui. Pops up an arbitrary MUI object.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Popobject_Follow | V7 | Yes | OM_NEW/OM_SET/OM_GET; default TRUE matches spec |
| MUIA_Popobject_Light | V7 | Yes | OM_NEW/OM_GET only, not settable after creation (matches ISG spec loosely, Zune omits OM_SET case) |
| MUIA_Popobject_Object | V7 | Yes | OM_NEW/OM_GET (I.G as documented) |
| MUIA_Popobject_ObjStrHook | V7 | Yes | OM_NEW/OM_SET/OM_GET |
| MUIA_Popobject_StrObjHook | V7 | Yes | OM_NEW/OM_SET/OM_GET |
| MUIA_Popobject_Volatile | V7 | Yes | OM_NEW/OM_SET/OM_GET; default TRUE |
| MUIA_Popobject_WindowHook | V9 | Yes | OM_NEW/OM_SET/OM_GET |
| MUIM_Popstring_Close (override) | V7 | Yes | Overridden behavior via close_hook triggering objstr_hook |

- Zune-only: none beyond inherited Popstring methods; MUIM_Show/MUIM_Hide/MUIM_Draw overridden internally to sync popup window position/visibility (implementation detail, not new API).

## popasl

Superclass: Popstring.mui. Wraps standard ASL requesters (file/font/etc).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Popasl_Active | V7 | Yes | OM_GET only, matches ..G spec |
| MUIA_Popasl_StartHook | V7 | Yes | OM_NEW/OM_SET |
| MUIA_Popasl_StopHook | V7 | Yes | OM_NEW/OM_SET |
| MUIA_Popasl_Type | V7 | Yes | OM_NEW only (I.G), used to AllocAslRequest |

- Zune-only: none. Behavior (spawning a subprocess `Asl_Entry` to run AslRequest async) is an implementation detail; ASL tags pass-through via `msg->ops_AttrList` to `AllocAslRequest` as MUI5 docs mention.
- Note: class compiled conditionally under `ZUNE_BUILTIN_POPASL`.

## poplist

Superclass: Popobject.mui. Simple predefined string-list popup.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Poplist_Array | V8 | Yes | OM_NEW only (I..), builds internal ListObject with MUIA_List_SourceArray |

- Zune-only: none; internal hooks (PoplistStrObjFunc/PoplistObjStrFunc) wire up StrObjHook/ObjStrHook automatically — matches documented purpose of simplifying Popobject usage, no new public API.
- Note: class compiled conditionally under `ZUNE_BUILTIN_POPLIST`.

## popscreen

Superclass: Popobject.mui. MUI5 wiki explicitly marks this "a private class" with no documented attributes/methods.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| (none documented) | — | — | MUI5 wiki page has no MUIA_Popscreen_*/MUIM_Popscreen_* entries |

- Zune-only: no public MUIA_Popscreen_* attributes defined either (matches MUI5 — private class). Internal hooks populate list from `LockPubScreenList()`/public screen list automatically. Class compiled conditionally under `ZUNE_BUILTIN_POPSCREEN`.

## poppen

Superclass: Pendisplay.mui. Pen/color-picker popup button.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Pendisplay_Spec (inherited, used by Poppen) | (Pendisplay class) | Yes | Read via `get(obj, MUIA_Pendisplay_Spec, ...)`, set on close-OK; implemented in Pendisplay superclass, not Poppen itself |
| MUIA_Window_Title (inherited, used to title popup) | (Window class) | Yes | Parsed in OM_NEW, stored, applied to popup WindowObject |
| MUIM_Cleanup (auto-cancels popup) | (Area class) | Partial | Zune has no explicit MUIM_Cleanup override in Poppen; popup teardown instead handled via MUIM_Hide and MUIM_DisconnectParent — behavior differs slightly from documented "cancelled on MUIM_Cleanup" |

- MUI5 defines no MUIA_Poppen_*/MUIM_Poppen_* public identifiers; Zune matches this — its `MUIM_Poppen_OpenWindow`/`MUIM_Poppen_CloseWindow` are marked `/* PRIV */` in popframe.h-style comments (private, internal only), consistent with spec silence.
- Zune-only (private/internal): MUIM_Poppen_OpenWindow, MUIM_Poppen_CloseWindow (both marked PRIV in header).
- Note: class compiled conditionally under `ZUNE_BUILTIN_POPPEN`.

## popframe

No MUI5 wiki page exists for "Popframe" — confirmed absent from the wiki's class index (verified via wiki page list and direct raw-content fetch, both 404/absent). This is an **AROS/Zune-specific class** (superclass: Framedisplay.mui, a frame-spec picker popup, analogous to Poppen/Popimage but for MUI frame specs).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIM_Popframe_OpenWindow | n/a (Zune-only) | Yes | Private (marked PRIV), opens Frameadjust popup |
| MUIM_Popframe_CloseWindow | n/a (Zune-only) | Yes | Private (marked PRIV), applies MUIA_Framedisplay_Spec on OK |
| MUIA_Window_Title (inherited, used) | n/a | Yes | Parsed in OM_NEW like Poppen |

- Entire class is a Zune-only extension mirroring Poppen's pattern for frame specs instead of pens; no MUI5 equivalent to compare against.
- Note: class compiled conditionally under `ZUNE_BUILTIN_POPFRAME`.

## popimage

No MUI5 wiki page exists for "Popimage" — the wiki index (crawled directly) lists Popasl, Poplist, Popobject, Poppen, Popscreen, Popstring only; Popimage is absent. This is an **AROS/Zune-specific class** (superclass: Imagedisplay.mui, an image-spec picker popup, same pattern as Poppen/Popframe).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIM_Popimage_OpenWindow | n/a (Zune-only) | Yes | Private (marked PRIV), opens Imageadjust popup |
| MUIM_Popimage_CloseWindow | n/a (Zune-only) | Yes | Private (marked PRIV), applies MUIA_Imagedisplay_Spec on OK |
| MUIA_Imageadjust_Type (inherited, used) | n/a | Yes | Parsed in OM_NEW, passed to Imageadjust child, default MUIV_Imageadjust_Type_All |
| MUIA_Window_Title (inherited, used) | n/a | Yes | Parsed in OM_NEW like Poppen/Popframe |

- Entire class is a Zune-only extension; no MUI5 equivalent to compare against.
- Note: class compiled conditionally under `ZUNE_BUILTIN_POPIMAGE`.

---

# Zune vs MUI5 — Batch 7

Zune source root: `workbench/libs/muimaster/classes/`

## Notify

`notify.c` / `notify.h`. Superclass of all MUI classes (`ROOTCLASS`). MUI5: Notify.mui, superclass rootclass, V4+.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_ApplicationObject | V4 | Yes | OM_GET via mnd_GlobalInfo |
| MUIA_AppMessage | V5 | Yes | stored in na_AppMessage, set+get |
| MUIA_HelpLine | V4 | Yes | OM_NEW/SET/GET |
| MUIA_HelpNode | V4 | Yes | OM_NEW/SET/GET |
| MUIA_NoNotify | V7 | Yes | OM_SET only (write-only per spec) |
| MUIA_NoNotifyMethod | V20 | No | not present in notify.h/.c |
| MUIA_ObjectID | V11 | Yes | OM_NEW/SET/GET |
| MUIA_Parent | V11 | Yes | get-only, uses mnd_ParentObject |
| MUIA_Revision | V4 | Yes | hardcoded `__revision`=1 |
| MUIA_UserData | V4 | Yes | OM_NEW/SET/GET |
| MUIA_Version | V4 | Yes | hardcoded `__version`=1 |
| MUIM_CallHook | V4 | Yes | calls CallHookPkt |
| MUIM_Export | V12 | Partial | dummy (returns TRUE, no actual export) |
| MUIM_FindObject | V13 | No | not implemented in this class |
| MUIM_FindUData | V8 | Yes | implemented |
| MUIM_GetConfigItem | V11 | Yes | queries Configdata via MUIM_Dataspace_Find |
| MUIM_GetUData | V8 | Yes | implemented |
| MUIM_Import | V12 | Partial | dummy (returns TRUE, no actual import) |
| MUIM_KillNotify | V4 | Yes | implemented |
| MUIM_KillNotifyObj | V16 | Yes | implemented |
| MUIM_MultiSet | V7 | Yes | implemented |
| MUIM_NoNotifySet | V9 | Yes | implemented via SetAttrs+MUIA_NoNotify |
| MUIM_Notify | V4 | Yes | full implementation incl. MUIV_EveryTime, ParseIX |
| MUIM_Set | V4 | Yes | implemented |
| MUIM_SetAsString | V4 | Yes | implemented via RawDoFmt |
| MUIM_SetUData | V8 | Yes | implemented |
| MUIM_SetUDataOnce | V11 | Partial | dispatched to same handler as SetUData (not "once" semantics) |
| MUIM_WriteLong | V6 | Yes | implemented |
| MUIM_WriteString | V6 | Yes | implemented |

Zune-only extensions:
- `MUIM_ConnectParent` / `MUIM_DisconnectParent` (Zune V1, private) — internal parent-linking, not part of MUI5 API.

## Boopsi

`boopsi.c` / `boopsi.h` / `boopsi_private.h`. MUI5: Boopsi.mui, superclass Gadget.mui (Zune: superclass Area).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Boopsi_Class | V4 | Yes | OM_NEW/SET |
| MUIA_Boopsi_ClassID | V4 | Yes | OM_NEW/SET |
| MUIA_Boopsi_MinWidth | V4 | Yes | OM_NEW/SET (bug: MaxHeight case sets minwidth, see below) |
| MUIA_Boopsi_MinHeight | V4 | Yes | OM_NEW/SET |
| MUIA_Boopsi_MaxWidth | V4 | Yes | OM_NEW/SET |
| MUIA_Boopsi_MaxHeight | V4 | Partial | OM_NEW case erroneously writes to `boopsi_minwidth` instead of maxheight (copy-paste bug); boopsi_maxheight only gets MUI_MAXMAX default |
| MUIA_Boopsi_Object | V4 | Yes | OM_GET |
| MUIA_Boopsi_Remember | V4 | Yes | OM_NEW, builds remember taglist |
| MUIA_Boopsi_Smart | V9 | Partial | stored in boopsi_smart but never read/used elsewhere in file |
| MUIA_Boopsi_TagDrawInfo | V4 | Yes | OM_NEW/SET, used in Show |
| MUIA_Boopsi_TagScreen | V4 | Yes | OM_NEW/SET, used in Show |
| MUIA_Boopsi_TagWindow | V4 | Yes | OM_NEW/SET, used in Show |

Zune-only extensions:
- `MUIA_Boopsi_OnlyTrigger` (private, used internally by MUIM_HandleEvent for IDCMP_IDCMPUPDATE forwarding).

Note: whole class is compiled only `#if ZUNE_BUILTIN_BOOPSI`.

## Semaphore

`semaphore.c` / `semaphore.h`. MUI5: Semaphore.mui, superclass rootclass, V11.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIM_Semaphore_Attempt | V11 | Yes | wraps AttemptSemaphore |
| MUIM_Semaphore_AttemptShared | V11 | Yes | wraps AttemptSemaphoreShared |
| MUIM_Semaphore_Obtain | V11 | Yes | wraps ObtainSemaphore |
| MUIM_Semaphore_ObtainShared | V11 | Yes | wraps ObtainSemaphoreShared |
| MUIM_Semaphore_Release | V11 | Yes | wraps ReleaseSemaphore |

No MUIA_ attributes documented in MUI5 for this class; Zune defines none either.

No Zune-only extensions found.

## Process

`process.c` / `process.h` / `process_private.h`. MUI5: Process.mui, superclass Semaphore.mui, V20.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Process_AutoLaunch | V20 | Yes | OM_NEW only (defaults TRUE, matches spec) |
| MUIA_Process_Name | V20 | Yes | OM_NEW only |
| MUIA_Process_Priority | V20 | Yes | OM_NEW only, defaults to caller's priority |
| MUIA_Process_SourceClass | V20 | Yes | OM_NEW only |
| MUIA_Process_SourceObject | V20 | Yes | OM_NEW only |
| MUIA_Process_StackSize | V20 | Partial | OM_NEW only; Zune default 40000 vs MUI5-documented default 32K |
| MUIA_Process_Task | V20 | Yes | OM_GET |
| MUIM_Process_Kill | V20 | Yes | implemented, polls + signals SIGBREAKF_CTRL_C |
| MUIM_Process_Launch | V20 | Yes | implemented via CreateNewProc |
| MUIM_Process_Process | V20 | Yes | base impl just calls super; meant to be overridden by subclass |
| MUIM_Process_Signal | V20 | Yes | implemented |

Notes:
- Class superclass in Zune is `MUIC_Semaphore`, matching MUI5.
- Dispatcher bug: `case OM_GET:` in `Process_Dispatcher` calls `Process__OM_SET` instead of `Process__OM_GET` (typo — OM_GET attributes like MUIA_Process_Task would not resolve correctly through the dispatcher as written).
- Whole class compiled only `#if ZUNE_BUILTIN_PROCESS`.

No Zune-only extensions found.

## Dataspace

`dataspace.c` / `dataspace.h`. MUI5: Dataspace.mui, superclass Semaphore.mui, V11 (some members V20/V21).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Dataspace_Count | V20 | No | not implemented (no OM_GET case) |
| MUIA_Dataspace_Pool | V11 | Yes | OM_NEW only |
| MUIM_Dataspace_Add | V11 | Yes | implemented, replaces existing id |
| MUIM_Dataspace_Clear | V11 | Yes | implemented |
| MUIM_Dataspace_Find | V11 | Yes | implemented (linear search) |
| MUIM_Dataspace_Get | V21 | No | not implemented |
| MUIM_Dataspace_Merge | V11 | Partial | stub, returns 1 without merging anything |
| MUIM_Dataspace_ReadIFF | V11 | Yes | implemented, with truncation guard |
| MUIM_Dataspace_Remove | V11 | Yes | implemented |
| MUIM_Dataspace_WriteIFF | V11 | Yes | implemented, handles endian conversion |

All methods correctly wrapped in MUIM_Semaphore_Obtain/Release for thread safety, matching MUI5's documented superclass rationale (Semaphore.mui exists to protect Dataspace access across tasks).

No Zune-only extensions found.

## Configdata

`configdata.c` / `configdata.h`. **No MUI5 wiki page exists for this class** (confirmed 404 on raw wiki source) — this is an AROS/Zune-specific class built on top of Dataspace to manage Zune's own preferences system (image specs, frame specs, keyboard shortcuts, window/group spacing, fonts, etc.), not part of the original MUI5 API.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Configdata_Application | n/a (Zune) | Yes | OM_NEW, ties to app for prefs file lookup |
| MUIA_Configdata_ApplicationBase | n/a (Zune) | Yes | OM_NEW |
| MUIA_Configdata_ZunePrefs | n/a (Zune, PRIV) | Yes | OM_GET, returns pointer to internal ZunePrefsNew struct |
| MUIM_Configdata_GetString | n/a (Zune) | Yes | implemented, falls back to builtin defaults |
| MUIM_Configdata_GetULong | n/a (Zune) | Yes | implemented |
| MUIM_Configdata_SetULong | n/a (Zune) | Yes | implemented, drops to dataspace-remove if == default |
| MUIM_Configdata_SetImspec | n/a (Zune) | Yes | implemented |
| MUIM_Configdata_SetFramespec | n/a (Zune) | Yes | implemented |
| MUIM_Configdata_SetFont | n/a (Zune) | Yes | implemented |
| MUIM_Configdata_Save | n/a (Zune) | Yes | implemented, writes IFF PREF/MUIC |
| MUIM_Configdata_Load | n/a (Zune) | Yes | implemented, reads IFF PREF/MUIC |
| MUIM_Configdata_SetPenspec | n/a (Zune) | Yes | implemented |
| MUIM_Configdata_SetString | n/a (Zune) | Yes | implemented |
| MUIM_Configdata_LoadPubScreens | n/a (Zune, priv) | Yes | implemented, reads env:Zune/PublicScreens.iff |
| MUIM_Configdata_GetPubScrnDesc | n/a (Zune, priv) | Yes | implemented |
| MUIM_Configdata_GetWindowPos | n/a (Zune, priv) | Yes | implemented, handles endian swap |
| MUIM_Configdata_SetWindowPos | n/a (Zune, priv) | Yes | implemented, handles endian swap |
| MUICFG_* config item IDs (~100 constants) | n/a (Zune) | Yes | large table of default values (colors, frames, images, keys) drives Zune's internal look & feel; entirely AROS-specific |

Superclass is `MUIC_Dataspace`, consistent with how MUI itself is documented to use "subclasses of dataspace class to handle all its configuration data."

## Settings

`settings.c` / `settings.h`. **No MUI5 wiki page exists for this class** (confirmed 404) — appears to be a Zune-internal preferences-editor group widget (builds a listview + popimage layout plus a child Settingsgroup object), not a documented MUI5 class.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| (none) | n/a | n/a | Class defines no MUIA_/MUIM_ of its own; only handles OM_NEW to build its internal GUI (ListviewObject + two Popimage objects + a Settingsgroup child) |

Superclass: `MUIC_Group`. Purely a composite/container widget with no custom attributes or methods exposed.

## Settingsgroup

`settingsgroup.c` / `settingsgroup.h` / `settingsgroup_private.h`. **No MUI5 wiki page exists for this class** (confirmed 404), despite the method IDs in the header carrying "/* MUI: V11 */" comments (likely copied from another class's ID-allocation era, not an indication of a real documented MUI5 class).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIM_Settingsgroup_ConfigToGadgets | n/a (Zune) | Partial | dispatched but stub body, returns 0 and does nothing |
| MUIM_Settingsgroup_GadgetsToConfig | n/a (Zune) | Partial | dispatched but stub body, returns 0 and does nothing |

Superclass: `MUIC_Group`. Instance data (`Settingsgroup_DATA`) is just a placeholder `int dummy`. Whole class compiled only `#if ZUNE_BUILTIN_SETTINGSGROUP`. This class appears to be an unfinished/placeholder mechanism intended to sync a group of settings-widgets to/from a Configdata object, but the sync logic was never implemented.

---

# Zune vs MUI5 — Batch 8

Classes covered: Aboutmui, Menuitem/Menu/Menustrip, Knob, Penadjust, Pendisplay, Palette, Volumelist, Mccprefs, Flexgroup, Frameadjust, Framedisplay, Title.

Source: `/Users/bsek/src/aros/raspi_aarch64/workbench/libs/muimaster/classes/`

---

## Aboutmui

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Aboutmui` — Superclass `Window.mui`. Zune's version subclasses `MUIC_Window` too (`_MUI_Aboutmui_desc` superclass = `MUIC_Window`).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Aboutmui_Application | V11 | Yes | Handled in `Aboutmui__OM_NEW`; adds obj to app, wires close-request notify |

- Zune-only: none. Implementation builds a standard about window (image + text) internally; matches MUI5 behavior description closely.

---

## Menuitem / Menu / Menustrip

MUI5 wiki: `MUI_Menuitem`, `MUI_Menu`, `MUI_Menustrip` (all subclass `Family.mui`, as in Zune: `_MUI_Menuitem_desc`/`_MUI_Menu_desc`/`_MUI_Menustrip_desc` all use `MUIC_Family` as superclass).

### Menuitem.mui

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Menuitem_AISSName | V21 | No | Not defined in menuitem.h |
| MUIA_Menuitem_Checked | V8 | Yes | OM_NEW/SET/GET handled, drives mutual-exclude logic |
| MUIA_Menuitem_Checkit | V8 | Yes | Full support |
| MUIA_Menuitem_CommandString | V16 | Yes | Full support |
| MUIA_Menuitem_CopyStrings | V16 | No | Title stored by pointer only, never copied |
| MUIA_Menuitem_Enabled | V8 | Yes | Full support |
| MUIA_Menuitem_Exclude | V8 | Yes | Full support, drives Checked mutual exclusion |
| MUIA_Menuitem_FreeImage | V20 | No | No image support at all |
| MUIA_Menuitem_Image | V20 | No | Not implemented |
| MUIA_Menuitem_Menuitem | V20 | No | Not implemented |
| MUIA_Menuitem_Shortcut | V8 | Yes | Full support |
| MUIA_Menuitem_Title | V8 | Yes | Full support |
| MUIA_Menuitem_Toggle | V8 | Yes | Full support |
| MUIA_Menuitem_Trigger | V8 | Yes | Get/Set supported |

- Zune-only: `MUIA_Menuitem_NewMenu` (builds/returns a `struct NewMenu *` tree from children — internal gadtools bridge), internal `MUIA_Menuitem_Type` (private, used to distinguish menustrip/menu/menuitem for NewMenu building).

### Menu.mui

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Menu_CopyStrings | V20 | No | Not defined |
| MUIA_Menu_Enabled | V8 | Yes | Handled (shared code path with Menuitem) |
| MUIA_Menu_Title | V8 | Yes | Handled |

### Menustrip.mui

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Menustrip_CaseSensitive | V20 | No | Not defined |
| MUIA_Menustrip_Enabled | V8 | Yes | Handled |
| MUIM_Menustrip_InitChange | V20 | No | Not implemented |
| MUIM_Menustrip_ExitChange | V20 | No | Not implemented |
| MUIM_Menustrip_Popup | V20 | No | Not implemented |
| MUIM_Menustrip_WillOpen | V22 | No | Not implemented |

All three classes share one `Common_Dispatcher`/`Common__OM_NEW` implementation in menuitem.c; MUIM_Family_Insert/Remove/AddTail/AddHead and OM_ADDMEMBER/REMMEMBER trigger `MUIM_Application_UpdateMenus` — a Zune-internal rebuild mechanism, not from MUI5 spec.

---

## Knob

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Knob` — Superclass `Numeric.mui`, described only as "a knob the user may turn"; the wiki page documents no class-specific MUIA_/MUIM_ identifiers (all behavior comes from inherited Numeric.mui attributes such as MUIA_Numeric_Value/Min/Max).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| (none documented — class has no own attributes) | — | — | Zune knob.c likewise defines no MUIA_Knob_* — matches |

- Zune-only: none beyond inherited Numeric behavior. Implementation (`knob.c`) handles drawing (hand-coded RLE knob bitmap), mouse-drag angle tracking via `MUIM_Numeric_ScaleToValue`/`ValueToScale`, and `MUIM_AskMinMax`/`Draw`/`HandleEvent`/`Setup`/`Cleanup`. Superclass in Zune is `MUIC_Numeric`, matching MUI5.

---

## Penadjust

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Penadjust` — marked "This is a private class"; superclass `Register.mui` (matches Zune's `_MUI_Penadjust_desc` superclass `MUIC_Register`).

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Penadjust_PSIMode | V11 | No | Defined in header but never read/handled in OM_NEW/SET/GET in penadjust.c |

- Zune-only: `MUIA_Penadjust_Spec` (private, `PRIV` marked) — the actual pen-spec get/set attribute driving the three sub-pages (MUI list / colormap slider / RGB coloradjust). This is Zune's functional equivalent of what MUI5 presumably keeps fully private/undocumented.

---

## Pendisplay

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Pendisplay` — Superclass `Area.mui` (matches Zune: `MUIC_Area`). Inherited by Poppen.mui in MUI5 (Poppen not in this batch).

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Pendisplay_Pen | V13 | Yes | OM_GET handled, read-only pen number |
| MUIA_Pendisplay_Reference | V13 | Yes | Full support incl. notify chaining to referenced object |
| MUIA_Pendisplay_RGBcolor | V11 | Yes | Full get/set support |
| MUIA_Pendisplay_Spec | V11 | Yes | Full get/set support |
| MUIM_Pendisplay_SetColormap | V13 | Yes | Implemented |
| MUIM_Pendisplay_SetMUIPen | V13 | Yes | Implemented |
| MUIM_Pendisplay_SetRGB | V13 | Yes | Implemented |

- Zune-only: none additional; also implements `MUIM_DragQuery`/`MUIM_DragDrop` (drag & drop of pen/imagedisplay specs) which is standard MUI Area behavior, not a Pendisplay-specific extension, so not flagged as custom.

---

## Palette

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Palette` — flagged **OBSOLETE** in MUI5 docs (superseded by Poppen). Superclass `Group.mui` (matches Zune: `MUIC_Group`).

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Palette_Entries | V6 | Yes | OM_NEW/SET/GET handled |
| MUIA_Palette_Groupable | V6 | Partial | Stored in OM_NEW/SET (`data->group`) but never actually used to group color changes — dead field |
| MUIA_Palette_Names | V6 | Yes | Full get/set, used in display hook |

- Zune-only: none formally, but OM_GET also answers `MUIA_Coloradjust_Red/Green/Blue/RGB` directly on the Palette object itself (proxying the internal coloradjust child) — a convenience not in the MUI5 spec text.

---

## Volumelist

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Volumelist` — Superclass `List.mui` (matches Zune: `MUIC_List`).

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Volumelist_ExampleMode | V20 | No | Not defined anywhere in volumelist.h/.c |

- Zune-only: none. `Volumelist__OM_NEW` just populates the list (devices/volumes/assigns with size info) via construct/destruct/display hooks; no class-specific attributes are exposed at all in Zune, header only declares `MUIB_Volumelist` and the class descriptor.

---

## Mccprefs

MUI5: `https://github.com/amiga-mui/muidev/wiki/MUI_Mccprefs` — Superclass `Group.mui` (matches Zune: `MUIC_Group`), base class for `.mcp` configuration classes.

| Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIM_Mccprefs_ConfigToGadgets | V11 | No | Not implemented — Zune's Mccprefs.c is a near-empty stub |
| MUIM_Mccprefs_GadgetsToConfig | V11 | No | Not implemented |
| MUIM_Mccprefs_RegisterGadget | V20 | No | Not implemented |

- Zune-only: none. `mccprefs.c` only implements OM_NEW (empty tag loop) and forwards everything else to superclass — essentially a placeholder class with no real functionality yet.

---

## Flexgroup

**No MUI5 wiki page** — `MUI_Flexgroup` and the `.md` wiki source both 404. This is an AROS/Zune-specific extension, not part of the MUI5 spec. Confirmed AROS-original via copyright header "Copyright (C) 2026, The AROS Development Team" and file comment describing it as a CSS-flexbox-style layout group built via `MUIA_Group_LayoutHook`.

Current state (flexgroup.c/.h are locally modified, uncommitted): implements direction/justify/align/gap layout using a custom `MUI_LayoutMsg` hook (`Flexgroup_LayoutFunc`), plus CSS-like flex-grow/flex-shrink algorithms (`flex_grow`/`flex_shrink`) keyed off each child's existing `MUIA_HorizWeight`/`MUIA_VertWeight`. flex-wrap explicitly NOT implemented (documented limitation in file header: AskMinMax can't report width-dependent height).

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Flexgroup_Direction | n/a (Zune-only) | Yes | Row/Column, OM_NEW/SET/GET |
| MUIA_Flexgroup_Justify | n/a (Zune-only) | Yes | Start/End/Center/SpaceBetween/SpaceAround/SpaceEvenly |
| MUIA_Flexgroup_Align | n/a (Zune-only) | Yes | Stretch/Start/End/Center |
| MUIA_Flexgroup_Gap | n/a (Zune-only) | Yes | Inter-child gap in pixels |

- All four attributes above are AROS/Zune extensions (no MUI5 equivalent exists — CSS-flexbox concept doesn't exist in classic MUI). Class also intercepts/reclaims `MUIA_Group_LayoutHook` if a caller tries to set it, since Flexgroup owns the layout hook itself (with a `bug()` warning).

---

## Frameadjust

**No MUI5 wiki page** — `MUI_Frameadjust` 404s. AROS/Zune-specific (used internally by the prefs/mcc editor GUI to let a user visually pick+tune a frame spec).

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Frameadjust_Spec | n/a (Zune-only) | Yes | OM_NEW parses it; OM_GET rebuilds spec string from internal state; no OM_SET handler (spec can only be set at creation) |

- Zune-only extension entirely: builds a full editor GUI (frame preview via Framedisplay, spacing sliders, rounded-frame controls, built-in/custom frame swatches) — this is Zune-internal tooling, not part of MUI5's public API surface.

---

## Framedisplay

**No MUI5 wiki page** — `MUI_Framedisplay` 404s. AROS/Zune-specific (renders a `MUI_FrameSpec` for preview purposes, used by Frameadjust).

| Attribute | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Framedisplay_Spec | n/a (Zune-only) | Yes | Full get/set, triggers redraw on set |

- Zune-only extension entirely. Also implements `MUIM_DragQuery`/`MUIM_DragDrop` for drag-and-drop of frame specs between Framedisplay instances — Zune-internal convenience, no MUI5 counterpart.

---

## Title

MUI5 wiki page **exists**: `https://github.com/amiga-mui/muidev/wiki/MUI_Title` — described as a modern Register.mui replacement (object-based tab titles, unlimited tabs w/ scroll buttons, superclass `Group.mui`). However, Zune's `title.c`/`title.h` implementation is a much older/simpler tab-strip helper class (2012, "code taken from OWB's tabs handling") — it does **not** implement the documented MUI5 V20+ Title API at all. Zune's `title.h` declares zero attributes/methods of its own.

| Attribute/Method | MUI5 version | In Zune? | Notes |
|---|---|---|---|
| MUIA_Title_Clickable | V20 | No | Not defined |
| MUIA_Title_Closable | V20 | No | Not defined |
| MUIA_Title_EventHandlerPriority | V20 | No | Not defined |
| MUIA_Title_Newable | V20 | No | Not defined |
| MUIA_Title_OnLastClose | V21 | No | Not defined |
| MUIA_Title_Position | V20 | No | Not defined |
| MUIA_Title_Sortable | V20 | No | Not defined |
| MUIM_Title_Close | V20 | No | Not implemented |
| MUIM_Title_FindPage | V22 | No | Not implemented |
| MUIM_Title_New | V20 | No | Not implemented |

- Zune-only: internal `MUIV_Tabs_Top`/`MUIV_Tabs_Left` location constants and a private `Tabs_Layout_Function` layout hook; `data->location` is set once at creation (always `MUIV_Tabs_Top`) with no attribute exposed to change it externally. Effectively Zune's Title class is a minimal, name-only match to MUI5's Title.mui — it shares the class name and Group.mui superclass but implements none of the documented V20+ tab-management API (no closable/newable/sortable tabs, no per-tab object titles). This is a significant functional gap versus the real MUI5 spec, not just missing extras.
