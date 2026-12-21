/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: Zune front end for the file requester.
*/

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/utility.h>
#include <proto/alib.h>
#include <proto/muimaster.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/dosasl.h>
#include <dos/datetime.h>
#include <workbench/startup.h>
#include <workbench/workbench.h>
#include <libraries/gadtools.h>
#include <libraries/mui.h>
#include <string.h>

#include "asl_intern.h"
#include "filereqsupport.h"
#include "filereqhooks.h"

#define CATCOMP_NUMBERS
#include "strings.h"

#define DEBUG 0
#include <aros/debug.h>

struct Library *MUIMasterBase;

struct LayoutData *AllocCommon(ULONG, struct IntReq *, APTR, struct AslBase_intern *);
VOID FreeCommon(struct LayoutData *, struct AslBase_intern *);

#define ZFR_CLASSIC_VAR     "ASLClassic"
#define ZFR_BOOKMARKS       "ENV:Sys/asl.bookmarks"
#define ZFR_BOOKMARKS_ARC   "ENVARC:Sys/asl.bookmarks"
#define ZFR_DEF_WIDTH       600

extern const struct IntFileReq def_filereq;

/* Return IDs; menu items return their FRMEN_* user data */
enum
{
    ID_OK = 0x1000,
    ID_CANCEL,
    ID_PARENT,
    ID_DRAWER_ACK,
    ID_PATTERN_ACK,
    ID_FILE_ACK,
    ID_FILE_CHANGED,
    ID_LIST_ACTIVE,
    ID_LIST_DCLICK,
    ID_PLACE_ACTIVE,
    ID_BM_ADD,
    ID_BM_REM,
    ID_BM_REMCUR,
    ID_BM_DRAG,
    ID_DROP,
    ID_SUB_OK,
    ID_SUB_CANCEL,
    ID_KEY_UP,
    ID_KEY_DOWN
};

/* Sidebar sections, in display order */
enum
{
    PL_BOOKMARKS_HDR,
    PL_BOOKMARK,
    PL_VOLUMES_HDR,
    PL_VOLUME,
    PL_ASSIGNS_HDR,
    PL_ASSIGN
};

struct ZFRPlace
{
    LONG    kind;
    STRPTR  name;   /* sort key */
    STRPTR  path;   /* NULL for headers */
    STRPTR  disp;
};

struct ZFREntry
{
    STRPTR              name;
    LONG                type;
    ULONG               size;
    struct DateStamp    date;
    char                sizestr[16];
    char                datestr[LEN_DATSTRING];
    char                timestr[LEN_DATSTRING];
};

struct ZFRData
{
    struct AslBase_intern   *AslBase;
    struct IntFileReq       *ifreq;
    struct FileRequester    *req;
    Object                  *app, *win, *root;
    Object                  *files, *places;
    Object                  *drawer, *pattern, *file;
    struct Window           *iwin;
    struct MsgPort          *parentport;
    ULONG                   parentmask;
    APTR                    filepool, placepool;
    struct Hook             filedisphook, filecmphook;
    struct Hook             placedisphook, placecmphook;
    struct Hook             drophook;
    struct MUI_CustomClass  *placesclass;
    Object                  *placeslv, *ctxmenu, *ctxrem, *menustrip;
    struct ZFRPlace         *ctxplace;
    BOOL                    dropped, dropbookmark;
    char                    dropdrawer[MAX_PATH_LEN];
    char                    dropfile[MAX_FILE_LEN];
};

/*****************************************************************************************/

static STRPTR ZStr(struct ZFRData *zd, LONG id)
{
    return GetString(id, GetIR(zd->ifreq)->ir_Catalog, zd->AslBase);
}

static STRPTR ZContents(Object *str)
{
    STRPTR s = NULL;

    get(str, MUIA_String_Contents, &s);
    return s ? s : (STRPTR)"";
}

static void ZFRULongToStr(ULONG v, char *buf)
{
    char tmp[12];
    int  i = 0;

    do { tmp[i++] = '0' + v % 10; v /= 10; } while (v);
    while (i) *buf++ = tmp[--i];
    *buf = '\0';
}

static STRPTR PoolString(APTR pool, CONST_STRPTR a, CONST_STRPTR b)
{
    ULONG  la = strlen(a), lb = b ? strlen(b) : 0;
    STRPTR s  = AllocPooled(pool, la + lb + 1);

    if (s)
    {
        memcpy(s, a, la);
        if (lb) memcpy(s + la, b, lb);
        s[la + lb] = '\0';
    }
    return s;
}

/*****************************************************************************************/

AROS_UFH3S(APTR, ZFRFileDisplayFunc,
    AROS_UFHA(struct Hook *,     hook,  A0),
    AROS_UFHA(STRPTR *,          array, A2),
    AROS_UFHA(struct ZFREntry *, e,     A1))
{
    AROS_USERFUNC_INIT

    if (e)
    {
        array[0] = e->name;
        array[1] = (e->type > 0) ? ZStr(hook->h_Data, MSG_FILEREQ_LV_DRAWER) : (STRPTR)e->sizestr;
        array[2] = e->datestr;
        array[3] = e->timestr;
    }
    return NULL;

    AROS_USERFUNC_EXIT
}

/* Same ordering rules as FRCompareDirectoryNodes() */
AROS_UFH3S(LONG, ZFRFileCompareFunc,
    AROS_UFHA(struct Hook *,     hook, A0),
    AROS_UFHA(struct ZFREntry *, e2,   A2),
    AROS_UFHA(struct ZFREntry *, e1,   A1))
{
    AROS_USERFUNC_INIT

    struct IntFileReq *ifreq = ((struct ZFRData *)hook->h_Data)->ifreq;
    LONG pri1 = (e1->type > 0) ? 1 : 0;
    LONG pri2 = (e2->type > 0) ? 1 : 0;
    LONG diff = (pri2 - pri1) * -((LONG)ifreq->ifr_SortDrawers - 1);

    if (!diff)
    {
        switch (ifreq->ifr_SortBy)
        {
            case ASLFRSORTBY_Name:
                diff = Stricmp(e1->name, e2->name);
                break;

            case ASLFRSORTBY_Date:
                diff = CompareDates(&e2->date, &e1->date);
                break;

            case ASLFRSORTBY_Size:
                diff = (e1->size < e2->size) ? -1 : (e1->size > e2->size);
                break;
        }

        if (ifreq->ifr_SortOrder == ASLFRSORTORDER_Descend) diff = -diff;
    }
    return diff;

    AROS_USERFUNC_EXIT
}

AROS_UFH3S(APTR, ZFRPlaceDisplayFunc,
    AROS_UFHA(struct Hook *,     hook,  A0),
    AROS_UFHA(STRPTR *,          array, A2),
    AROS_UFHA(struct ZFRPlace *, p,     A1))
{
    AROS_USERFUNC_INIT

    if (p) array[0] = p->disp;
    return NULL;

    AROS_USERFUNC_EXIT
}

AROS_UFH3S(LONG, ZFRPlaceCompareFunc,
    AROS_UFHA(struct Hook *,     hook, A0),
    AROS_UFHA(struct ZFRPlace *, p2,   A2),
    AROS_UFHA(struct ZFRPlace *, p1,   A1))
{
    AROS_USERFUNC_INIT

    if (p1->kind != p2->kind) return p1->kind - p2->kind;
    return Stricmp(p1->name, p2->name);

    AROS_USERFUNC_EXIT
}

/* Copy what we need: the AppMessage is only valid during the notification */
AROS_UFH3S(IPTR, ZFRDropFunc,
    AROS_UFHA(struct Hook *, hook,   A0),
    AROS_UFHA(Object *,      obj,    A2),
    AROS_UFHA(IPTR *,        params, A1))
{
    AROS_USERFUNC_INIT

    struct ZFRData    *zd   = hook->h_Data;
    struct AppMessage *amsg = (struct AppMessage *)params[0];

    if (amsg && amsg->am_NumArgs > 0 && amsg->am_ArgList[0].wa_Lock &&
        NameFromLock(amsg->am_ArgList[0].wa_Lock, zd->dropdrawer, MAX_PATH_LEN))
    {
        STRPTR name = amsg->am_ArgList[0].wa_Name;

        Object *lv = zd->placeslv;
        WORD    x  = amsg->am_MouseX, y = amsg->am_MouseY;

        strncpy(zd->dropfile, name ? (char *)name : "", MAX_FILE_LEN - 1);
        zd->dropfile[MAX_FILE_LEN - 1] = '\0';
        zd->dropbookmark = x >= _left(lv) && x < _left(lv) + _width(lv) &&
                           y >= _top(lv) && y < _top(lv) + _height(lv);
        zd->dropped = TRUE;
        DoMethod(zd->app, MUIM_Application_ReturnID, ID_DROP);
    }
    return 0;

    AROS_USERFUNC_EXIT
}

/*****************************************************************************************/

static void ZFRSetBusy(struct ZFRData *zd, BOOL busy)
{
    if (!zd->iwin) return;

    if (busy)
        SetWindowPointer(zd->iwin, WA_BusyPointer, TRUE, WA_PointerDelay, TRUE, TAG_DONE);
    else
        SetWindowPointer(zd->iwin, TAG_DONE);
}

static struct ZFREntry *ZFRActiveEntry(struct ZFRData *zd)
{
    struct ZFREntry *e = NULL;

    DoMethod(zd->files, MUIM_List_GetEntry, MUIV_List_GetEntry_Active, (IPTR)&e);
    return e;
}

/* Jump to the first entry starting with the file string, like the classic requester */
static void ZFRTypeahead(struct ZFRData *zd)
{
    STRPTR name = ZContents(zd->file);
    ULONG  len  = strlen(name);
    LONG   i;

    if (!len || (zd->ifreq->ifr_Flags2 & FRF_DRAWERSONLY)) return;

    for (i = 0; ; i++)
    {
        struct ZFREntry *e = NULL;

        DoMethod(zd->files, MUIM_List_GetEntry, i, (IPTR)&e);
        if (!e) break;

        if (Strnicmp(e->name, name, len) == 0)
        {
            nnset(zd->files, MUIA_List_Active, i);
            DoMethod(zd->files, MUIM_List_Jump, MUIV_List_Jump_Active);
            break;
        }
    }
}

static BOOL ZFRScan(struct ZFRData *zd, STRPTR path)
{
    struct IntFileReq    *ifreq = zd->ifreq;
    struct FileInfoBlock *fib;
    UBYTE                 parsed[MAX_PATTERN_LEN * 2 + 3];
    UBYTE                *pat = NULL;
    BPTR                  lock;
    BOOL                  success = FALSE;

    ZFRSetBusy(zd, TRUE);

    set(zd->files, MUIA_List_Quiet, TRUE);
    DoMethod(zd->files, MUIM_List_Clear);

    if (zd->filepool) DeletePool(zd->filepool);
    zd->filepool = CreatePool(MEMF_ANY, 8192, 4096);

    if ((ifreq->ifr_Flags1 & FRF_DOPATTERNS) && zd->pattern)
    {
        STRPTR p = ZContents(zd->pattern);

        if (p[0] && ParsePatternNoCase(p, parsed, sizeof(parsed)) != -1) pat = parsed;
    }

    if (zd->filepool && (lock = Lock(path, ACCESS_READ)))
    {
        if ((fib = AllocDosObject(DOS_FIB, NULL)))
        {
            success = Examine(lock, fib);

            if (success && fib->fib_DirEntryType > 0)
            {
                while (ExNext(lock, fib))
                {
                    struct ZFREntry *e;
                    struct DateTime  dt;

                    if (!FRAcceptEntry(ifreq, zd->req, path, fib, pat)) continue;

                    if (!(e = AllocPooled(zd->filepool, sizeof(*e)))) break;
                    if (!(e->name = PoolString(zd->filepool, fib->fib_FileName, NULL))) break;

                    e->type = fib->fib_DirEntryType;
                    e->size = fib->fib_Size;
                    e->date = fib->fib_Date;
                    ZFRULongToStr(e->size, e->sizestr);

                    dt.dat_Stamp   = fib->fib_Date;
                    dt.dat_Format  = FORMAT_DEF;
                    dt.dat_Flags   = 0;
                    dt.dat_StrDay  = NULL;
                    dt.dat_StrDate = e->datestr;
                    dt.dat_StrTime = e->timestr;
                    if (!DateToStr(&dt)) e->datestr[0] = e->timestr[0] = '\0';

                    DoMethod(zd->files, MUIM_List_InsertSingle, (IPTR)e, MUIV_List_Insert_Bottom);
                }

                if (IoErr() == ERROR_NO_MORE_ENTRIES) SetIoErr(0);
            }
            FreeDosObject(DOS_FIB, fib);
        }
        UnLock(lock);
    }

    DoMethod(zd->files, MUIM_List_Sort);
    set(zd->files, MUIA_List_Quiet, FALSE);

    ZFRTypeahead(zd);
    ZFRSetBusy(zd, FALSE);

    return success;
}

static void ZFRUpdateBookmarkMenu(struct ZFRData *zd);

static BOOL ZFRNewPath(struct ZFRData *zd, CONST_STRPTR path)
{
    char buf[MAX_PATH_LEN];

    strncpy(buf, path, MAX_PATH_LEN - 1);
    buf[MAX_PATH_LEN - 1] = '\0';
    fixpath(buf);

    if (!FRValidPath(buf, zd->AslBase)) return FALSE;

    /* Clear the sidebar highlight so the same place can be clicked again */
    nnset(zd->places, MUIA_List_Active, MUIV_List_Active_Off);
    nnset(zd->drawer, MUIA_String_Contents, (IPTR)buf);
    ZFRUpdateBookmarkMenu(zd);
    return ZFRScan(zd, buf);
}

static BOOL ZFRAddPath(struct ZFRData *zd, CONST_STRPTR name)
{
    char buf[MAX_PATH_LEN];

    strncpy(buf, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    buf[MAX_PATH_LEN - 1] = '\0';
    if (!AddPart(buf, name, MAX_PATH_LEN)) return FALSE;

    return ZFRNewPath(zd, buf);
}

static void ZFRRescan(struct ZFRData *zd)
{
    char buf[MAX_PATH_LEN];

    strncpy(buf, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    buf[MAX_PATH_LEN - 1] = '\0';
    ZFRScan(zd, buf);
}

/* Same path arithmetic as FRParentPath(); at a root the sidebar takes over */
static void ZFRParent(struct ZFRData *zd)
{
    char buf[MAX_PATH_LEN];
    WORD len;
    BPTR lock;

    strncpy(buf, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    buf[MAX_PATH_LEN - 1] = '\0';
    fixpath(buf);

    len = strlen(buf);
    if (len == 0)
        strcpy(buf, "/");
    else if (len < MAX_PATH_LEN - 3)
    {
        if (buf[len - 1] == '/' || buf[len - 1] == ':')
            strcat(buf, "/");
        else
        {
            strcat(buf, "//");
            fixpath(buf);
        }
    }

    if ((lock = Lock(buf, ACCESS_READ)))
    {
        UnLock(lock);
        ZFRNewPath(zd, buf);
    }
    else
        set(zd->win, MUIA_Window_ActiveObject, (IPTR)zd->places);
}

/*****************************************************************************************/

static struct ZFRPlace *ZFRAddPlace(struct ZFRData *zd, LONG kind, CONST_STRPTR name,
                                    CONST_STRPTR path, CONST_STRPTR prefix)
{
    struct ZFRPlace *p = AllocPooled(zd->placepool, sizeof(*p));

    if (!p) return NULL;

    p->kind = kind;
    p->name = PoolString(zd->placepool, name, NULL);
    p->path = path ? PoolString(zd->placepool, path, NULL) : NULL;
    p->disp = PoolString(zd->placepool, prefix, name);

    if (!p->name || !p->disp || (path && !p->path)) return NULL;

    DoMethod(zd->places, MUIM_List_InsertSingle, (IPTR)p, MUIV_List_Insert_Bottom);
    return p;
}

/* Shown by last path component to keep the sidebar narrow */
static void ZFRAddBookmarkPlace(struct ZFRData *zd, CONST_STRPTR path)
{
    CONST_STRPTR name = FilePart(path);

    ZFRAddPlace(zd, PL_BOOKMARK, name[0] ? name : path, path, "\33I[6:22] ");
}

static void ZFRLoadBookmarks(struct ZFRData *zd)
{
    char buf[MAX_PATH_LEN];
    BPTR fh;

    if (!(fh = Open(ZFR_BOOKMARKS, MODE_OLDFILE))) return;

    while (FGets(fh, buf, sizeof(buf)))
    {
        char *nl = strchr(buf, '\n');

        if (nl) *nl = '\0';
        if (buf[0]) ZFRAddBookmarkPlace(zd, buf);
    }
    Close(fh);
}

static void ZFRWriteBookmarks(struct ZFRData *zd, CONST_STRPTR file)
{
    BPTR fh;
    LONG i;

    if (!(fh = Open(file, MODE_NEWFILE))) return;

    for (i = 0; ; i++)
    {
        struct ZFRPlace *p = NULL;

        DoMethod(zd->places, MUIM_List_GetEntry, i, (IPTR)&p);
        if (!p) break;

        if (p->kind == PL_BOOKMARK)
        {
            FPuts(fh, p->path);
            FPutC(fh, '\n');
        }
    }
    Close(fh);
}

static void ZFRSaveBookmarks(struct ZFRData *zd)
{
    ZFRWriteBookmarks(zd, ZFR_BOOKMARKS);
    ZFRWriteBookmarks(zd, ZFR_BOOKMARKS_ARC);
}

#define ZFR_MAXVOLS 64

static void ZFRBuildPlaces(struct ZFRData *zd)
{
    struct
    {
        char name[64];
        char dev[64];
    } vols[ZFR_MAXVOLS];
    struct DosList *dl;
    LONG            numvols = 0, i, j;

    set(zd->places, MUIA_List_Quiet, TRUE);
    DoMethod(zd->places, MUIM_List_Clear);

    if (zd->placepool) DeletePool(zd->placepool);
    if (!(zd->placepool = CreatePool(MEMF_ANY, 2048, 1024))) goto done;

    ZFRAddPlace(zd, PL_BOOKMARKS_HDR, ZStr(zd, MSG_FILEREQ_BOOKMARKS), NULL, "\33b");
    ZFRLoadBookmarks(zd);

    ZFRAddPlace(zd, PL_VOLUMES_HDR, ZStr(zd, MSG_FILEREQ_VOLUMES_GAD), NULL, "\33b");

    /* Copy names under the lock, add entries afterwards */
    dl = LockDosList(LDF_READ | LDF_VOLUMES);
    while ((dl = NextDosEntry(dl, LDF_VOLUMES)) && numvols < ZFR_MAXVOLS)
    {
        struct DosList *dev;
        ULONG           len;

        /* Skip ejected volumes */
        if (!dl->dol_Name || !dl->dol_Task) continue;

        len = AROS_BSTR_strlen(dl->dol_Name);
        if (len >= sizeof(vols[0].name)) continue;
        memcpy(vols[numvols].name, AROS_BSTR_ADDR(dl->dol_Name), len);
        vols[numvols].name[len] = '\0';
        vols[numvols].dev[0] = '\0';

        dev = LockDosList(LDF_READ | LDF_DEVICES);
        while ((dev = NextDosEntry(dev, LDF_DEVICES)))
        {
            if (dev->dol_Task == dl->dol_Task && dev->dol_Name)
            {
                STRPTR dname = AROS_BSTR_ADDR(dev->dol_Name);
                ULONG  dlen  = AROS_BSTR_strlen(dev->dol_Name);

                if (dlen && dname[dlen - 1] == '\0') dlen--;
                if (dlen < sizeof(vols[0].dev) - 1)
                {
                    memcpy(vols[numvols].dev, dname, dlen);
                    vols[numvols].dev[dlen] = '\0';
                }
                break;
            }
        }
        UnLockDosList(LDF_READ | LDF_DEVICES);

        numvols++;
    }
    UnLockDosList(LDF_READ | LDF_VOLUMES);

    for (i = 0; i < numvols; i++)
    {
        char  path[70];
        BOOL  dupe = FALSE;

        for (j = 0; j < numvols; j++)
            if (j != i && Stricmp(vols[i].name, vols[j].name) == 0) dupe = TRUE;

        /* Duplicate volume names: go through the device to avoid confusion */
        strcpy(path, (dupe && vols[i].dev[0]) ? vols[i].dev : vols[i].name);
        strcat(path, ":");
        strcat(vols[i].name, ":");

        ZFRAddPlace(zd, PL_VOLUME, vols[i].name, path, "\33I[6:23] ");
    }

    ZFRAddPlace(zd, PL_ASSIGNS_HDR, ZStr(zd, MSG_FILEREQ_ASSIGNS), NULL, "\33b");

    dl = LockDosList(LDF_READ | LDF_ASSIGNS);
    while ((dl = NextDosEntry(dl, LDF_ASSIGNS)))
    {
        char  name[70];
        ULONG len;

        if (!dl->dol_Name) continue;

        len = AROS_BSTR_strlen(dl->dol_Name);
        if (len >= sizeof(name) - 1) continue;
        memcpy(name, AROS_BSTR_ADDR(dl->dol_Name), len);
        name[len++] = ':';
        name[len] = '\0';

        ZFRAddPlace(zd, PL_ASSIGN, name, name, "\33I[6:22] ");
    }
    UnLockDosList(LDF_READ | LDF_ASSIGNS);

    DoMethod(zd->places, MUIM_List_Sort);

done:
    set(zd->places, MUIA_List_Quiet, FALSE);
    ZFRUpdateBookmarkMenu(zd);
}

static struct ZFRPlace *ZFRFindBookmark(struct ZFRData *zd, CONST_STRPTR path)
{
    LONG i;

    for (i = 0; ; i++)
    {
        struct ZFRPlace *p = NULL;

        DoMethod(zd->places, MUIM_List_GetEntry, i, (IPTR)&p);
        if (!p) return NULL;
        if (p->kind == PL_BOOKMARK && Stricmp(p->path, path) == 0) return p;
    }
}

/* Ghost the Bookmarks menu items that don't apply to the current drawer */
static void ZFRUpdateBookmarkMenu(struct ZFRData *zd)
{
    STRPTR  path   = ZContents(zd->drawer);
    BOOL    marked = ZFRFindBookmark(zd, path) != NULL;
    Object *add, *rem;

    if (!zd->menustrip) return;
    if ((add = (Object *)DoMethod(zd->menustrip, MUIM_FindUData, ID_BM_ADD)))
        set(add, MUIA_Menuitem_Enabled, path[0] && !marked);
    if ((rem = (Object *)DoMethod(zd->menustrip, MUIM_FindUData, ID_BM_REMCUR)))
        set(rem, MUIA_Menuitem_Enabled, marked);
}

static void ZFRAddBookmark(struct ZFRData *zd, CONST_STRPTR path)
{
    if (!path[0] || ZFRFindBookmark(zd, path)) return;

    ZFRAddBookmarkPlace(zd, path);
    DoMethod(zd->places, MUIM_List_Sort);
    ZFRSaveBookmarks(zd);
    ZFRUpdateBookmarkMenu(zd);
}

static void ZFRRemoveBookmark(struct ZFRData *zd, struct ZFRPlace *bm)
{
    LONG i;

    for (i = 0; ; i++)
    {
        struct ZFRPlace *p = NULL;

        DoMethod(zd->places, MUIM_List_GetEntry, i, (IPTR)&p);
        if (!p) return;

        if (p == bm)
        {
            DoMethod(zd->places, MUIM_List_Remove, i);
            ZFRSaveBookmarks(zd);
            ZFRUpdateBookmarkMenu(zd);
            return;
        }
    }
}

/* Bookmark the drawer being dragged from the file list */
static void ZFRBookmarkDragged(struct ZFRData *zd)
{
    struct ZFREntry *e = ZFRActiveEntry(zd);
    char             path[MAX_PATH_LEN];

    if (!e || e->type <= 0) return;

    strncpy(path, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    path[MAX_PATH_LEN - 1] = '\0';
    if (AddPart(path, e->name, MAX_PATH_LEN)) ZFRAddBookmark(zd, path);
}

/* Sidebar list: takes drawers dragged from the file list, builds the bookmark context menu */
BOOPSI_DISPATCHER(IPTR, ZFRPlacesDispatcher, cl, obj, msg)
{
    struct ZFRData *zd;

    switch (msg->MethodID)
    {
        case MUIM_DragQuery:
        {
            Object          *src = ((struct MUIP_DragQuery *)msg)->obj;
            struct ZFREntry *e;

            zd = (struct ZFRData *)XGET(obj, MUIA_UserData);
            if (src != zd->files && src != (Object *)XGET(zd->files, MUIA_Parent)) break;

            e = ZFRActiveEntry(zd);
            return (e && e->type > 0) ? MUIV_DragQuery_Accept : MUIV_DragQuery_Refuse;
        }

        case MUIM_DragDrop:
        {
            Object *src = ((struct MUIP_DragDrop *)msg)->obj;

            zd = (struct ZFRData *)XGET(obj, MUIA_UserData);
            if (src != zd->files && src != (Object *)XGET(zd->files, MUIA_Parent)) break;

            DoMethod(zd->app, MUIM_Application_ReturnID, ID_BM_DRAG);
            return 0;
        }

        case MUIM_ContextMenuBuild:
        {
            struct MUIP_ContextMenuBuild   *cmb = (struct MUIP_ContextMenuBuild *)msg;
            struct MUI_List_TestPos_Result  pos;
            struct ZFRPlace                *p = NULL;

            zd = (struct ZFRData *)XGET(obj, MUIA_UserData);
            DoMethod(obj, MUIM_List_TestPos, cmb->mx, cmb->my, (IPTR)&pos);
            if (pos.entry != -1) DoMethod(obj, MUIM_List_GetEntry, pos.entry, (IPTR)&p);

            /* Remove acts on the bookmark under the mouse */
            zd->ctxplace = (p && p->kind == PL_BOOKMARK) ? p : NULL;
            set(zd->ctxrem, MUIA_Menuitem_Enabled, zd->ctxplace != NULL);
            break;
        }

        case MUIM_ContextMenuChoice:
            zd = (struct ZFRData *)XGET(obj, MUIA_UserData);
            DoMethod(zd->app, MUIM_Application_ReturnID,
                     XGET(((struct MUIP_ContextMenuChoice *)msg)->item, MUIA_UserData));
            return 0;
    }

    return DoSuperMethodA(cl, obj, msg);
}
BOOPSI_DISPATCHER_END

/*****************************************************************************************/

static void ZFRDrainParent(struct ZFRData *zd)
{
    struct IntuiMessage *imsg;

    while ((imsg = (struct IntuiMessage *)GetMsg(zd->parentport)))
    {
        ForwardForeignIntuiMsg(GetIR(zd->ifreq), zd->req, imsg, zd->AslBase);
        ReplyMsg((struct Message *)imsg);
    }
}

static ULONG ZFRInput(struct ZFRData *zd, ULONG *sigs)
{
    ULONG id = DoMethod(zd->app, MUIM_Application_NewInput, (IPTR)sigs);

    if (id == 0 && *sigs)
    {
        *sigs = Wait(*sigs | zd->parentmask);
        if (*sigs & zd->parentmask) ZFRDrainParent(zd);
    }
    return id;
}

/* Small modal string requester; returns TRUE if confirmed */
static BOOL ZFRAskString(struct ZFRData *zd, LONG titleid, LONG okid, LONG cancelid,
                         STRPTR buf, LONG buflen)
{
    Object *sw, *str, *ok, *cancel;
    ULONG   sigs = 0, id = 0;

    sw = WindowObject,
        MUIA_Window_Title, (IPTR)ZStr(zd, titleid),
        MUIA_Window_RefWindow, (IPTR)zd->win,
        MUIA_Window_LeftEdge, MUIV_Window_LeftEdge_Centered,
        MUIA_Window_TopEdge, MUIV_Window_TopEdge_Centered,
        MUIA_Window_Width, MUIV_Window_Width_MinMax(30),
        WindowContents, VGroup,
            Child, str = StringObject,
                StringFrame,
                MUIA_String_Contents, (IPTR)buf,
                MUIA_String_MaxLen, buflen,
                MUIA_CycleChain, 1,
            End,
            Child, HGroup,
                Child, ok = SimpleButton(ZStr(zd, okid)),
                Child, HSpace(0),
                Child, cancel = SimpleButton(ZStr(zd, cancelid)),
            End,
        End,
    End;

    if (!sw) return FALSE;

    set(ok, MUIA_CycleChain, 1);
    set(cancel, MUIA_CycleChain, 1);

    DoMethod(zd->app, OM_ADDMEMBER, (IPTR)sw);
    DoMethod(ok, MUIM_Notify, MUIA_Pressed, FALSE, (IPTR)zd->app, 2, MUIM_Application_ReturnID, ID_SUB_OK);
    DoMethod(str, MUIM_Notify, MUIA_String_Acknowledge, MUIV_EveryTime, (IPTR)zd->app, 2, MUIM_Application_ReturnID, ID_SUB_OK);
    DoMethod(cancel, MUIM_Notify, MUIA_Pressed, FALSE, (IPTR)zd->app, 2, MUIM_Application_ReturnID, ID_SUB_CANCEL);
    DoMethod(sw, MUIM_Notify, MUIA_Window_CloseRequest, TRUE, (IPTR)zd->app, 2, MUIM_Application_ReturnID, ID_SUB_CANCEL);

    set(zd->win, MUIA_Window_Sleep, TRUE);
    set(sw, MUIA_Window_ActiveObject, (IPTR)str);
    set(sw, MUIA_Window_Open, TRUE);

    if (XGET(sw, MUIA_Window_Open))
    {
        while (id != ID_SUB_OK && id != ID_SUB_CANCEL && id != (ULONG)MUIV_Application_ReturnID_Quit)
        {
            id = ZFRInput(zd, &sigs);

            /* AbortAslRequest() while the dialog is up: pass it on to the main loop */
            if (id == ID_CANCEL)
            {
                DoMethod(zd->app, MUIM_Application_ReturnID, ID_CANCEL);
                break;
            }
        }

        if (id == ID_SUB_OK)
        {
            strncpy(buf, ZContents(str), buflen - 1);
            buf[buflen - 1] = '\0';
        }
    }

    set(sw, MUIA_Window_Open, FALSE);
    set(zd->win, MUIA_Window_Sleep, FALSE);
    DoMethod(zd->app, OM_REMMEMBER, (IPTR)sw);
    MUI_DisposeObject(sw);

    return id == ID_SUB_OK;
}

/* Name the Delete/Rename menu items act on: the file string, else the active entry */
static STRPTR ZFRTargetName(struct ZFRData *zd)
{
    struct ZFREntry *e;

    if (zd->file && ZContents(zd->file)[0]) return ZContents(zd->file);
    if ((e = ZFRActiveEntry(zd))) return e->name;
    return NULL;
}

static void ZFRDelete(struct ZFRData *zd)
{
    char   path[MAX_PATH_LEN];
    STRPTR name = ZFRTargetName(zd);

    if (!name) return;

    strncpy(path, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    path[MAX_PATH_LEN - 1] = '\0';
    if (!AddPart(path, name, MAX_PATH_LEN)) return;

    if (MUI_Request(zd->app, zd->win, 0, ZStr(zd, MSG_FILEREQ_DELETE_TITLE),
                    ZStr(zd, MSG_FILEREQ_DELETE_OKCANCEL),
                    ZStr(zd, MSG_FILEREQ_DELETE_MSG), (IPTR)path) == 1)
    {
        if (!DeleteFile(path)) DisplayBeep(zd->iwin->WScreen);
        if (zd->file) nnset(zd->file, MUIA_String_Contents, (IPTR)"");
        ZFRRescan(zd);
    }
}

static void ZFRNewDrawer(struct ZFRData *zd)
{
    char name[MAX_FILE_LEN], path[MAX_PATH_LEN];
    BPTR lock;

    strncpy(name, ZStr(zd, MSG_FILEREQ_CREATEDRAWER_DEFNAME), MAX_FILE_LEN - 1);
    name[MAX_FILE_LEN - 1] = '\0';

    if (!ZFRAskString(zd, MSG_FILEREQ_CREATEDRAWER_TITLE, MSG_FILEREQ_CREATEDRAWER_OK,
                      MSG_FILEREQ_CREATEDRAWER_CANCEL, name, MAX_FILE_LEN) || !name[0])
        return;

    strncpy(path, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    path[MAX_PATH_LEN - 1] = '\0';
    if (!AddPart(path, name, MAX_PATH_LEN)) return;

    if ((lock = CreateDir(path)))
        UnLock(lock);
    else
        DisplayBeep(zd->iwin->WScreen);

    ZFRRescan(zd);
}

static void ZFRRename(struct ZFRData *zd)
{
    char   oldpath[MAX_PATH_LEN], newpath[MAX_PATH_LEN], name[MAX_FILE_LEN];
    STRPTR target = ZFRTargetName(zd);

    if (!target) return;

    strncpy(name, target, MAX_FILE_LEN - 1);
    name[MAX_FILE_LEN - 1] = '\0';

    strncpy(oldpath, ZContents(zd->drawer), MAX_PATH_LEN - 1);
    oldpath[MAX_PATH_LEN - 1] = '\0';
    strcpy(newpath, oldpath);
    if (!AddPart(oldpath, name, MAX_PATH_LEN)) return;

    if (!ZFRAskString(zd, MSG_FILEREQ_RENAME_TITLE, MSG_FILEREQ_RENAME_OK,
                      MSG_FILEREQ_RENAME_CANCEL, name, MAX_FILE_LEN) || !name[0])
        return;

    if (!AddPart(newpath, name, MAX_PATH_LEN)) return;

    if (Rename(oldpath, newpath))
    {
        if (zd->file) nnset(zd->file, MUIA_String_Contents, (IPTR)name);
    }
    else
        DisplayBeep(zd->iwin->WScreen);

    ZFRRescan(zd);
}

static void ZFRSelectPattern(struct ZFRData *zd)
{
    char  pat[MAX_PATTERN_LEN];
    UBYTE parsed[MAX_PATTERN_LEN * 2 + 3];
    LONG  i;

    strcpy(pat, "#?");
    if (!ZFRAskString(zd, MSG_FILEREQ_SELECT_TITLE, MSG_FILEREQ_SELECT_OK,
                      MSG_FILEREQ_SELECT_CANCEL, pat, MAX_PATTERN_LEN))
        return;

    if (ParsePatternNoCase(pat, parsed, sizeof(parsed)) == -1) return;

    for (i = 0; ; i++)
    {
        struct ZFREntry *e = NULL;

        DoMethod(zd->files, MUIM_List_GetEntry, i, (IPTR)&e);
        if (!e) break;

        if (e->type < 0 && MatchPatternNoCase(parsed, e->name))
            DoMethod(zd->files, MUIM_List_Select, i, MUIV_List_Select_On, NULL);
    }
}

/* Workbench icon drop: on the sidebar a drawer becomes a bookmark, elsewhere show it */
static void ZFRHandleDrop(struct ZFRData *zd)
{
    zd->dropped = FALSE;

    if (zd->dropbookmark)
    {
        char path[MAX_PATH_LEN];
        BOOL isdir = TRUE;

        strcpy(path, zd->dropdrawer);
        if (zd->dropfile[0])
        {
            struct FileInfoBlock *fib;
            BPTR                  lock;

            isdir = FALSE;
            if (AddPart(path, zd->dropfile, MAX_PATH_LEN) && (lock = Lock(path, ACCESS_READ)))
            {
                if ((fib = AllocDosObject(DOS_FIB, NULL)))
                {
                    isdir = Examine(lock, fib) && fib->fib_DirEntryType > 0;
                    FreeDosObject(DOS_FIB, fib);
                }
                UnLock(lock);
            }
        }
        if (isdir) ZFRAddBookmark(zd, path);
        return;
    }

    if (zd->dropfile[0])
    {
        ZFRNewPath(zd, zd->dropdrawer);
        if (zd->file)
        {
            set(zd->file, MUIA_String_Contents, (IPTR)zd->dropfile);
        }
    }
    else
        ZFRNewPath(zd, zd->dropdrawer);

    DoMethod(zd->win, MUIM_Window_ToFront);
    set(zd->win, MUIA_Window_Activate, TRUE);
}

/*****************************************************************************************/

/* Fill in the requester results; mirrors FRGetSelectedFiles() */
static BOOL ZFRFinish(struct ZFRData *zd)
{
    struct AslBase_intern *AslBase = zd->AslBase;
    struct IntReq         *intreq  = GetIR(zd->ifreq);
    struct IntFileReq     *ifreq   = zd->ifreq;
    struct FileRequester  *req     = zd->req;
    STRPTR                 name;

    MyFreeVecPooled(req->fr_Drawer, AslBase);
    req->fr_Drawer = NULL;
    MyFreeVecPooled(req->fr_File, AslBase);
    req->fr_File = NULL;
    MyFreeVecPooled(req->fr_Pattern, AslBase);
    req->fr_Pattern = NULL;

    StripRequester(req, ASL_FileRequest, AslBase);

    if (!(req->fr_Drawer = VecPooledCloneString(ZContents(zd->drawer), NULL, intreq->ir_MemPool, AslBase)))
        return FALSE;
    ifreq->ifr_Drawer = req->fr_Drawer;

    name = (ifreq->ifr_Flags2 & FRF_DRAWERSONLY) ? (STRPTR)"" : ZContents(zd->file);
    if (!(req->fr_File = VecPooledCloneString(name, NULL, intreq->ir_MemPool, AslBase)))
        return FALSE;
    ifreq->ifr_File = req->fr_File;

    if (ifreq->ifr_Flags1 & FRF_DOPATTERNS)
    {
        if (!(req->fr_Pattern = VecPooledCloneString(ZContents(zd->pattern), NULL, intreq->ir_MemPool, AslBase)))
            return FALSE;
        ifreq->ifr_Pattern = req->fr_Pattern;
    }

    req->fr_NumArgs = 0;

    if (ifreq->ifr_Flags1 & FRF_DOMULTISELECT)
    {
        BPTR lock;

        if ((lock = Lock(req->fr_Drawer, ACCESS_READ)))
        {
            LONG          pos = MUIV_List_NextSelected_Start, numselected = 0, i = 0;
            struct WBArg *wbarg;

            for (;;)
            {
                DoMethod(zd->files, MUIM_List_NextSelected, (IPTR)&pos);
                if (pos == MUIV_List_NextSelected_End) break;
                numselected++;
            }

            if ((wbarg = MyAllocVecPooled(intreq->ir_MemPool,
                                          sizeof(struct WBArg) * (numselected > 1 ? numselected : 1), AslBase)))
            {
                req->fr_ArgList = wbarg;

                /* Several selected: take the list; otherwise just the file string */
                if (numselected > 1)
                {
                    pos = MUIV_List_NextSelected_Start;
                    while (i < numselected)
                    {
                        struct ZFREntry *e = NULL;

                        DoMethod(zd->files, MUIM_List_NextSelected, (IPTR)&pos);
                        if (pos == MUIV_List_NextSelected_End) break;

                        DoMethod(zd->files, MUIM_List_GetEntry, pos, (IPTR)&e);
                        if (e && (wbarg->wa_Name = VecPooledCloneString(e->name, NULL, intreq->ir_MemPool, AslBase)))
                        {
                            wbarg->wa_Lock = lock;
                            wbarg++;
                            i++;
                        }
                    }
                }
                else if (req->fr_File[0])
                {
                    if ((wbarg->wa_Name = VecPooledCloneString(req->fr_File, NULL, intreq->ir_MemPool, AslBase)))
                    {
                        wbarg->wa_Lock = lock;
                        i++;
                    }
                }

                if (i == 0)
                {
                    MyFreeVecPooled(req->fr_ArgList, AslBase);
                    req->fr_ArgList = NULL;
                }
                else
                {
                    req->fr_NumArgs = i;
                    lock = BNULL;
                }
            }

            if (lock) UnLock(lock);
        }
    }

    if (ifreq->ifr_GetSortBy)      *ifreq->ifr_GetSortBy      = ifreq->ifr_SortBy;
    if (ifreq->ifr_GetSortOrder)   *ifreq->ifr_GetSortOrder   = ifreq->ifr_SortOrder;
    if (ifreq->ifr_GetSortDrawers) *ifreq->ifr_GetSortDrawers = ifreq->ifr_SortDrawers;

    return TRUE;
}

/* Return in the file string: paths navigate, a plain name accepts */
static BOOL ZFRFileAck(struct ZFRData *zd)
{
    char   name[MAX_FILE_LEN], check[MAX_PATH_LEN];
    BOOL   isfile = TRUE;
    BPTR   lock;

    strncpy(name, ZContents(zd->file), MAX_FILE_LEN - 1);
    name[MAX_FILE_LEN - 1] = '\0';

    if (!strchr(name, ':') && !strchr(name, '/')) return TRUE;

    if (strcmp(name, ":") == 0)
    {
        ZFRNewPath(zd, name);
        nnset(zd->file, MUIA_String_Contents, (IPTR)"");
        return FALSE;
    }
    if (strcmp(name, "/") == 0)
    {
        ZFRParent(zd);
        nnset(zd->file, MUIA_String_Contents, (IPTR)"");
        return FALSE;
    }

    if (strchr(name, ':'))
        strcpy(check, name);
    else
    {
        strncpy(check, ZContents(zd->drawer), MAX_PATH_LEN - 1);
        check[MAX_PATH_LEN - 1] = '\0';
        AddPart(check, name, MAX_PATH_LEN);
    }

    if ((lock = Lock(check, ACCESS_READ)))
    {
        struct FileInfoBlock *fib;

        if ((fib = AllocDosObject(DOS_FIB, NULL)))
        {
            if (Examine(lock, fib) && fib->fib_DirEntryType > 0) isfile = FALSE;
            FreeDosObject(DOS_FIB, fib);
        }
        UnLock(lock);
    }

    if (isfile)
    {
        char *fp = FilePart(check);

        strncpy(name, fp, MAX_FILE_LEN - 1);
        name[MAX_FILE_LEN - 1] = '\0';
        *fp = '\0';
        ZFRNewPath(zd, check);
        nnset(zd->file, MUIA_String_Contents, (IPTR)name);
    }
    else
    {
        ZFRNewPath(zd, check);
        nnset(zd->file, MUIA_String_Contents, (IPTR)"");
    }

    set(zd->win, MUIA_Window_ActiveObject, (IPTR)zd->file);
    return FALSE;
}

/*****************************************************************************************/

static Object *ZFRMakeMenu(struct ZFRData *zd)
{
    struct IntFileReq *ifreq = zd->ifreq;
    struct NewMenu nm[] =
    {
        {NM_TITLE, (STRPTR)MSG_FILEREQ_MEN_CONTROL                                                                 }, /*  0 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_LASTNAME        , 0, 0       , 0       , (APTR)FRMEN_LASTNAME    }, /*  1 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_NEXTNAME        , 0, 0       , 0       , (APTR)FRMEN_NEXTNAME    }, /*  2 */
        {NM_ITEM, NM_BARLABEL                                                                                      }, /*  3 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_RESTORE         , 0, 0       , 0       , (APTR)FRMEN_RESTORE     }, /*  4 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_PARENT          , 0, 0       , 0       , (APTR)FRMEN_PARENT      }, /*  5 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_VOLUMES         , 0, 0       , 0       , (APTR)FRMEN_VOLUMES     }, /*  6 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_UPDATE          , 0, 0       , 0       , (APTR)FRMEN_UPDATE      }, /*  7 */
        {NM_ITEM, NM_BARLABEL                                                                                      }, /*  8 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_DELETE          , 0, 0       , 0       , (APTR)FRMEN_DELETE      }, /*  9 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_CREATEDRAWER    , 0, 0       , 0       , (APTR)FRMEN_NEWDRAWER   }, /* 10 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_RENAME          , 0, 0       , 0       , (APTR)FRMEN_RENAME      }, /* 11 */
        {NM_ITEM, NM_BARLABEL                                                                                      }, /* 12 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_SELECT          , 0, 0       , 0       , (APTR)FRMEN_SELECT      }, /* 13 */
        {NM_ITEM, NM_BARLABEL                                                                                      }, /* 14 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_OK              , 0, 0       , 0       , (APTR)FRMEN_OK          }, /* 15 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_CONTROL_CANCEL          , 0, 0       , 0       , (APTR)FRMEN_CANCEL      }, /* 16 */
        {NM_TITLE, (STRPTR)MSG_FILEREQ_MEN_FILELIST                                                                }, /* 17 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTNAME       , 0, CHECKIT, 2 + 4    , (APTR)FRMEN_BYNAME      }, /* 18 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTDATE       , 0, CHECKIT, 1 + 4    , (APTR)FRMEN_BYDATE      }, /* 19 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTSIZE       , 0, CHECKIT, 1 + 2    , (APTR)FRMEN_BYSIZE      }, /* 20 */
        {NM_ITEM, NM_BARLABEL                                                                                      }, /* 21 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTUP         , 0, CHECKIT, 32       , (APTR)FRMEN_ASCENDING   }, /* 22 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTDOWN       , 0, CHECKIT, 16       , (APTR)FRMEN_DESCENDING  }, /* 23 */
        {NM_ITEM, NM_BARLABEL                                                                                      }, /* 24 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTDRAWERFIRST, 0, CHECKIT, 256 + 512, (APTR)FRMEN_DRAWERSFIRST}, /* 25 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTDRAWERSAME , 0, CHECKIT, 128 + 512, (APTR)FRMEN_DRAWERSMIX  }, /* 26 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_MEN_FILELIST_SORTDRAWERLAST , 0, CHECKIT, 128 + 256, (APTR)FRMEN_DRAWERSLAST }, /* 27 */
        {NM_TITLE, (STRPTR)MSG_FILEREQ_BOOKMARKS                                                                   }, /* 28 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_BOOKMARK_ADD                , 0, 0       , 0       , (APTR)ID_BM_ADD         }, /* 29 */
        {NM_ITEM, (STRPTR)MSG_FILEREQ_BOOKMARK_REMOVE             , 0, 0       , 0       , (APTR)ID_BM_REMCUR      }, /* 30 */
        {NM_END                                                                                                    }  /* 31 */
    };

    LocalizeMenus(nm, GetIR(ifreq)->ir_Catalog, zd->AslBase);

    nm[18 + ifreq->ifr_SortBy     ].nm_Flags |= CHECKED;
    nm[22 + ifreq->ifr_SortOrder  ].nm_Flags |= CHECKED;
    nm[25 + ifreq->ifr_SortDrawers].nm_Flags |= CHECKED;

    if (!(ifreq->ifr_Flags1 & FRF_DOMULTISELECT))
    {
        nm[13].nm_Type = NM_IGNORE;
        nm[14].nm_Type = NM_IGNORE;
    }
    if (ifreq->ifr_Flags2 & FRF_DRAWERSONLY)
        nm[11].nm_Type = NM_IGNORE;

    /* Zune copies nothing but the label pointers, which live in the catalog */
    return MUI_MakeObject(MUIO_MenustripNM, (IPTR)nm, 0);
}

static BOOL ZFRMakeGUI(struct ZFRData *zd, struct LayoutData *ld)
{
    struct AslBase_intern *AslBase = zd->AslBase;
    struct IntReq         *intreq  = GetIR(zd->ifreq);
    struct IntFileReq     *ifreq   = zd->ifreq;
    BOOL    dopatterns  = (ifreq->ifr_Flags1 & FRF_DOPATTERNS) ? TRUE : FALSE;
    BOOL    drawersonly = (ifreq->ifr_Flags2 & FRF_DRAWERSONLY) ? TRUE : FALSE;
    Object *ok, *cancel, *parent, *fields, *menu;
    STRPTR  title, oktext, canceltext;
    LONG    left, top, width, height;

    title = intreq->ir_TitleText ? intreq->ir_TitleText
                                 : GetString(intreq->ir_TitleID, intreq->ir_Catalog, AslBase);
    oktext = intreq->ir_PositiveText ? intreq->ir_PositiveText : ZStr(zd, MSG_FILEREQ_POSITIVE_GAD);
    canceltext = intreq->ir_NegativeText ? intreq->ir_NegativeText : ZStr(zd, MSG_FILEREQ_NEGATIVE_GAD);

    /* ir_Width/Height are outer sizes, Zune wants inner ones */
    if (intreq->ir_Flags & IF_SIZE_REL)
    {
        width  = MUIV_Window_Width_Visible(AslBase->Prefs.ap_RelativeWidth);
        height = MUIV_Window_Height_Visible(AslBase->Prefs.ap_RelativeHeight);
        intreq->ir_Flags &= ~IF_SIZE_REL;
    }
    else if (intreq->ir_Width == def_filereq.ifr_IntReq.ir_Width &&
             intreq->ir_Height == def_filereq.ifr_IntReq.ir_Height)
    {
        /* Untouched library default: leave room for the sidebar */
        width  = ZFR_DEF_WIDTH;
        height = intreq->ir_Height - ld->ld_WBorTop - ld->ld_WBorBottom;
    }
    else
    {
        width  = intreq->ir_Width - ld->ld_WBorLeft - ld->ld_WBorRight;
        height = intreq->ir_Height - ld->ld_WBorTop - ld->ld_WBorBottom;
        if (width <= 0)  width  = MUIV_Window_Width_Default;
        if (height <= 0) height = MUIV_Window_Height_Default;
    }
    left = (intreq->ir_LeftEdge >= 0) ? intreq->ir_LeftEdge : MUIV_Window_LeftEdge_Centered;
    top  = (intreq->ir_TopEdge  >= 0) ? intreq->ir_TopEdge  : MUIV_Window_TopEdge_Centered;

    zd->filedisphook.h_Entry  = (APTR)AROS_ASMSYMNAME(ZFRFileDisplayFunc);
    zd->filedisphook.h_Data   = zd;
    zd->filecmphook.h_Entry   = (APTR)AROS_ASMSYMNAME(ZFRFileCompareFunc);
    zd->filecmphook.h_Data    = zd;
    zd->placedisphook.h_Entry = (APTR)AROS_ASMSYMNAME(ZFRPlaceDisplayFunc);
    zd->placedisphook.h_Data  = zd;
    zd->placecmphook.h_Entry  = (APTR)AROS_ASMSYMNAME(ZFRPlaceCompareFunc);
    zd->placecmphook.h_Data   = zd;
    zd->drophook.h_Entry      = (APTR)AROS_ASMSYMNAME(ZFRDropFunc);
    zd->drophook.h_Data       = zd;

    fields = ColGroup(2),
        Child, Label2(ZStr(zd, MSG_FILEREQ_DRAWER_LABEL)),
        Child, HGroup,
            MUIA_Group_Spacing, 2,
            Child, zd->drawer = StringObject,
                StringFrame,
                MUIA_String_Contents, (IPTR)(ifreq->ifr_Drawer ? ifreq->ifr_Drawer : (STRPTR)""),
                MUIA_String_MaxLen, MAX_PATH_LEN,
                MUIA_CycleChain, 1,
            End,
            Child, parent = SimpleButton(ZStr(zd, MSG_FILEREQ_PARENT_GAD)),
        End,
    End;

    if (fields && dopatterns)
    {
        Object *lab = Label2(ZStr(zd, MSG_FILEREQ_PATTERN_LABEL));

        zd->pattern = StringObject,
            StringFrame,
            MUIA_String_Contents, (IPTR)(ifreq->ifr_Pattern ? ifreq->ifr_Pattern : (STRPTR)""),
            MUIA_String_MaxLen, MAX_PATTERN_LEN,
            MUIA_CycleChain, 1,
        End;
        if (lab) DoMethod(fields, OM_ADDMEMBER, (IPTR)lab);
        if (zd->pattern) DoMethod(fields, OM_ADDMEMBER, (IPTR)zd->pattern);
    }

    if (fields && !drawersonly)
    {
        Object *lab = Label2(ZStr(zd, MSG_FILEREQ_FILE_LABEL));

        zd->file = StringObject,
            StringFrame,
            MUIA_String_Contents, (IPTR)(ifreq->ifr_File ? ifreq->ifr_File : (STRPTR)""),
            MUIA_String_MaxLen, MAX_FILE_LEN,
            MUIA_CycleChain, 1,
        End;
        if (lab) DoMethod(fields, OM_ADDMEMBER, (IPTR)lab);
        if (zd->file) DoMethod(fields, OM_ADDMEMBER, (IPTR)zd->file);
    }

    menu = zd->menustrip = ZFRMakeMenu(zd);

    if (!(zd->placesclass = MUI_CreateCustomClass(NULL, MUIC_List, NULL, 0, ZFRPlacesDispatcher)))
    {
        if (fields) MUI_DisposeObject(fields);
        if (menu) MUI_DisposeObject(menu);
        return FALSE;
    }

    zd->ctxmenu = MenustripObject,
        Child, MenuObjectT(ZStr(zd, MSG_FILEREQ_BOOKMARKS)),
            Child, MenuitemObject,
                MUIA_Menuitem_Title, (IPTR)ZStr(zd, MSG_FILEREQ_BOOKMARK_ADD) + 2,
                MUIA_UserData, ID_BM_ADD,
            End,
            Child, zd->ctxrem = MenuitemObject,
                MUIA_Menuitem_Title, (IPTR)ZStr(zd, MSG_FILEREQ_BOOKMARK_REMOVE) + 2,
                MUIA_UserData, ID_BM_REM,
            End,
        End,
    End;

    zd->app = ApplicationObject,
        MUIA_Application_Title, (IPTR)"ASL",
        MUIA_Application_Base, (IPTR)"ASL",
        MUIA_Application_UseCommodities, FALSE,
        MUIA_Application_UseRexx, FALSE,
        SubWindow, zd->win = WindowObject,
            MUIA_Window_Title, (IPTR)title,
            MUIA_Window_Screen, (IPTR)ld->ld_Screen,
            MUIA_Window_LeftEdge, left,
            MUIA_Window_TopEdge, top,
            MUIA_Window_Width, width,
            MUIA_Window_Height, height,
            MUIA_Window_Activate, !(intreq->ir_Flags & IF_OPENINACTIVE),
            MUIA_Window_AppWindow, TRUE,
            menu ? MUIA_Window_Menustrip : TAG_IGNORE, (IPTR)menu,
            WindowContents, zd->root = VGroup,
                Child, HGroup,
                    Child, zd->placeslv = ListviewObject,
                        MUIA_HorizWeight, 30,
                        MUIA_Listview_List, zd->places = NewObject(zd->placesclass->mcc_Class, NULL,
                            InputListFrame,
                            MUIA_CycleChain, 1,
                            MUIA_UserData, (IPTR)zd,
                            MUIA_ContextMenu, (IPTR)zd->ctxmenu,
                            MUIA_List_AdjustWidth, TRUE,
                            MUIA_List_DisplayHook, (IPTR)&zd->placedisphook,
                            MUIA_List_CompareHook, (IPTR)&zd->placecmphook,
                            TAG_DONE),
                    End,
                    Child, BalanceObject, End,
                    Child, VGroup,
                        Child, ListviewObject,
                            MUIA_Listview_MultiSelect, (ifreq->ifr_Flags1 & FRF_DOMULTISELECT)
                                                       ? MUIV_Listview_MultiSelect_Default
                                                       : MUIV_Listview_MultiSelect_None,
                            MUIA_Listview_List, zd->files = ListObject,
                                InputListFrame,
                                MUIA_CycleChain, 1,
                                /* Dragging would replace drag-select in multi-select lists */
                                MUIA_Listview_DragType, (ifreq->ifr_Flags1 & FRF_DOMULTISELECT)
                                                        ? MUIV_Listview_DragType_None
                                                        : MUIV_Listview_DragType_Immediate,
                                MUIA_List_Format, (IPTR)"BAR,P=\33r BAR,BAR,",
                                MUIA_List_DisplayHook, (IPTR)&zd->filedisphook,
                                MUIA_List_CompareHook, (IPTR)&zd->filecmphook,
                            End,
                        End,
                        Child, fields,
                    End,
                End,
                Child, HGroup,
                    Child, ok = SimpleButton(oktext),
                    Child, HSpace(0),
                    Child, cancel = SimpleButton(canceltext),
                End,
            End,
        End,
    End;

    if (!zd->app) return FALSE;

    set(ok, MUIA_CycleChain, 1);
    set(cancel, MUIA_CycleChain, 1);
    set(parent, MUIA_CycleChain, 1);
    set(parent, MUIA_HorizWeight, 0);

#define RETID(obj, attr, val, id) \
    DoMethod(obj, MUIM_Notify, attr, val, (IPTR)zd->app, 2, MUIM_Application_ReturnID, id)

    RETID(ok, MUIA_Pressed, FALSE, ID_OK);
    RETID(cancel, MUIA_Pressed, FALSE, ID_CANCEL);
    RETID(parent, MUIA_Pressed, FALSE, ID_PARENT);
    RETID(zd->win, MUIA_Window_CloseRequest, TRUE, ID_CANCEL);
    RETID(zd->win, MUIA_Window_InputEvent, (IPTR)"esc", ID_CANCEL);
    RETID(zd->win, MUIA_Window_InputEvent, (IPTR)"up", ID_KEY_UP);
    RETID(zd->win, MUIA_Window_InputEvent, (IPTR)"down", ID_KEY_DOWN);
    RETID(zd->drawer, MUIA_String_Acknowledge, MUIV_EveryTime, ID_DRAWER_ACK);
    if (zd->pattern) RETID(zd->pattern, MUIA_String_Acknowledge, MUIV_EveryTime, ID_PATTERN_ACK);
    if (zd->file)
    {
        RETID(zd->file, MUIA_String_Acknowledge, MUIV_EveryTime, ID_FILE_ACK);
        RETID(zd->file, MUIA_String_Contents, MUIV_EveryTime, ID_FILE_CHANGED);
    }
    RETID(zd->files, MUIA_List_Active, MUIV_EveryTime, ID_LIST_ACTIVE);
    RETID(zd->files, MUIA_Listview_DoubleClick, TRUE, ID_LIST_DCLICK);
    RETID(zd->places, MUIA_List_Active, MUIV_EveryTime, ID_PLACE_ACTIVE);

#undef RETID

    DoMethod(zd->root, MUIM_Notify, MUIA_AppMessage, MUIV_EveryTime,
             (IPTR)zd->root, 3, MUIM_CallHook, (IPTR)&zd->drophook, MUIV_TriggerValue);

    set(zd->win, MUIA_Window_ActiveObject, (IPTR)(zd->file ? zd->file : zd->drawer));

    return TRUE;
}

/*****************************************************************************************/

static BOOL ZFRMenuPick(struct ZFRData *zd, ULONG id, BOOL *done)
{
    struct IntFileReq *ifreq = zd->ifreq;
    BOOL               resort = FALSE;

    switch (id)
    {
        case FRMEN_LASTNAME:
            set(zd->files, MUIA_List_Active, MUIV_List_Active_Up);
            break;

        case FRMEN_NEXTNAME:
            set(zd->files, MUIA_List_Active, MUIV_List_Active_Down);
            break;

        case FRMEN_RESTORE:
            if (zd->pattern) nnset(zd->pattern, MUIA_String_Contents, (IPTR)ifreq->ifr_Pattern);
            if (zd->file) nnset(zd->file, MUIA_String_Contents, (IPTR)ifreq->ifr_File);
            ZFRNewPath(zd, ifreq->ifr_Drawer ? ifreq->ifr_Drawer : (STRPTR)"");
            break;

        case FRMEN_PARENT:
            ZFRParent(zd);
            break;

        case FRMEN_VOLUMES:
            set(zd->win, MUIA_Window_ActiveObject, (IPTR)zd->places);
            break;

        case FRMEN_UPDATE:
            ZFRBuildPlaces(zd);
            ZFRRescan(zd);
            break;

        case FRMEN_DELETE:
            ZFRDelete(zd);
            break;

        case FRMEN_NEWDRAWER:
            ZFRNewDrawer(zd);
            break;

        case FRMEN_RENAME:
            ZFRRename(zd);
            break;

        case FRMEN_SELECT:
            ZFRSelectPattern(zd);
            break;

        case FRMEN_OK:
            *done = ZFRFinish(zd);
            return TRUE;

        case FRMEN_CANCEL:
            *done = TRUE;
            return FALSE;

        case FRMEN_BYNAME:      ifreq->ifr_SortBy      = ASLFRSORTBY_Name;         resort = TRUE; break;
        case FRMEN_BYDATE:      ifreq->ifr_SortBy      = ASLFRSORTBY_Date;         resort = TRUE; break;
        case FRMEN_BYSIZE:      ifreq->ifr_SortBy      = ASLFRSORTBY_Size;         resort = TRUE; break;
        case FRMEN_ASCENDING:   ifreq->ifr_SortOrder   = ASLFRSORTORDER_Ascend;    resort = TRUE; break;
        case FRMEN_DESCENDING:  ifreq->ifr_SortOrder   = ASLFRSORTORDER_Descend;   resort = TRUE; break;
        case FRMEN_DRAWERSFIRST:ifreq->ifr_SortDrawers = ASLFRSORTDRAWERS_First;   resort = TRUE; break;
        case FRMEN_DRAWERSMIX:  ifreq->ifr_SortDrawers = ASLFRSORTDRAWERS_Mix;     resort = TRUE; break;
        case FRMEN_DRAWERSLAST: ifreq->ifr_SortDrawers = ASLFRSORTDRAWERS_Last;    resort = TRUE; break;
    }

    if (resort) DoMethod(zd->files, MUIM_List_Sort);

    return FALSE;
}

/* Returns TRUE when the user accepted, FALSE on cancel */
static BOOL ZFREventLoop(struct ZFRData *zd)
{
    struct IntFileReq *ifreq   = zd->ifreq;
    ULONG              sigs    = 0;
    BOOL               done    = FALSE, success = FALSE;

    while (!done)
    {
        ULONG            id = ZFRInput(zd, &sigs);
        struct ZFREntry *e;
        struct ZFRPlace *p;

        switch (id)
        {
            case 0:
                break;

            case (ULONG)MUIV_Application_ReturnID_Quit:
            case ID_CANCEL:
                done = TRUE;
                break;

            case ID_OK:
                success = done = ZFRFinish(zd);
                break;

            case ID_PARENT:
                ZFRParent(zd);
                break;

            case ID_DRAWER_ACK:
            {
                char buf[MAX_PATH_LEN];

                strncpy(buf, ZContents(zd->drawer), MAX_PATH_LEN - 1);
                buf[MAX_PATH_LEN - 1] = '\0';
                if (!ZFRNewPath(zd, buf)) DisplayBeep(zd->iwin->WScreen);
                set(zd->win, MUIA_Window_ActiveObject, (IPTR)(zd->file ? zd->file : zd->drawer));
                break;
            }

            case ID_PATTERN_ACK:
                ZFRRescan(zd);
                break;

            case ID_FILE_ACK:
                if (ZFRFileAck(zd)) success = done = ZFRFinish(zd);
                break;

            case ID_FILE_CHANGED:
                ZFRTypeahead(zd);
                break;

            case ID_LIST_ACTIVE:
                if ((e = ZFRActiveEntry(zd)) && e->type < 0 && zd->file)
                    nnset(zd->file, MUIA_String_Contents, (IPTR)e->name);
                break;

            case ID_LIST_DCLICK:
                if ((e = ZFRActiveEntry(zd)))
                {
                    if (e->type > 0)
                    {
                        char name[MAX_FILE_LEN];

                        strncpy(name, e->name, MAX_FILE_LEN - 1);
                        name[MAX_FILE_LEN - 1] = '\0';
                        ZFRAddPath(zd, name);
                    }
                    else if (!(ifreq->ifr_Flags1 & FRF_DOSAVEMODE))
                        success = done = ZFRFinish(zd);
                }
                break;

            case ID_PLACE_ACTIVE:
                p = NULL;
                DoMethod(zd->places, MUIM_List_GetEntry, MUIV_List_GetEntry_Active, (IPTR)&p);
                if (p && p->path)
                {
                    char path[MAX_PATH_LEN];
                    LONG active = XGET(zd->places, MUIA_List_Active);

                    strncpy(path, p->path, MAX_PATH_LEN - 1);
                    path[MAX_PATH_LEN - 1] = '\0';
                    if (!ZFRNewPath(zd, path)) DisplayBeep(zd->iwin->WScreen);

                    /* ZFRNewPath() clears it; keep the highlight on the place just used */
                    nnset(zd->places, MUIA_List_Active, active);
                }
                break;

            /* Cursor keys move the file list from the string gadgets too */
            case ID_KEY_UP:
            case ID_KEY_DOWN:
            {
                Object *active = (Object *)XGET(zd->win, MUIA_Window_ActiveObject);

                if (active != zd->files && active != zd->places)
                    set(zd->files, MUIA_List_Active,
                        id == ID_KEY_UP ? MUIV_List_Active_Up : MUIV_List_Active_Down);
                break;
            }

            case ID_BM_ADD:
            {
                char path[MAX_PATH_LEN];

                strncpy(path, ZContents(zd->drawer), MAX_PATH_LEN - 1);
                path[MAX_PATH_LEN - 1] = '\0';
                ZFRAddBookmark(zd, path);
                break;
            }

            case ID_BM_REM:
                if (zd->ctxplace) ZFRRemoveBookmark(zd, zd->ctxplace);
                zd->ctxplace = NULL;
                break;

            case ID_BM_REMCUR:
                if ((p = ZFRFindBookmark(zd, ZContents(zd->drawer)))) ZFRRemoveBookmark(zd, p);
                break;

            case ID_BM_DRAG:
                ZFRBookmarkDragged(zd);
                break;

            case ID_DROP:
                if (zd->dropped) ZFRHandleDrop(zd);
                break;

            default:
                success = ZFRMenuPick(zd, id, &done);
                break;
        }
    }

    return success;
}

/*****************************************************************************************/

/* Returns 1 on success, 0 on cancel/failure, -1 if the classic requester should run */
LONG FRZuneRequest(struct ReqNode *reqnode, struct AslBase_intern *AslBase)
{
    struct IntReq     *intreq = reqnode->rn_IntReq;
    struct Library    *mmbase;
    struct LayoutData *ld;
    struct ZFRData    *zd;
    struct Process    *self;
    struct Window     *oldwinptr;
    char               dummy[2];
    LONG               result = -1;

    if (GetVar(ZFR_CLASSIC_VAR, dummy, sizeof(dummy), GVF_GLOBAL_ONLY) >= 0) return -1;

    if (!(mmbase = OpenLibrary(MUIMASTER_NAME, MUIMASTER_VMIN))) return -1;
    MUIMasterBase = mmbase;

    if (!(ld = AllocCommon(sizeof(struct ZFRData), intreq, reqnode->rn_Req, AslBase)))
    {
        CloseLibrary(mmbase);
        return 0;
    }

    zd = ld->ld_UserData;
    zd->AslBase = AslBase;
    zd->ifreq   = (struct IntFileReq *)intreq;
    zd->req     = (struct FileRequester *)reqnode->rn_Req;

    if (ZFRMakeGUI(zd, ld))
    {
        ZFRBuildPlaces(zd);

        set(zd->win, MUIA_Window_Open, TRUE);
        get(zd->win, MUIA_Window_Window, &zd->iwin);

        if (zd->iwin)
        {
            ZFRNewPath(zd, zd->ifreq->ifr_Drawer ? zd->ifreq->ifr_Drawer : (STRPTR)"");

            /* Shared IDCMP: keep serving the parent's port like HandleEvents() does */
            if (intreq->ir_Window && !(intreq->ir_Flags & IF_PRIVATEIDCMP) && intreq->ir_Window->UserPort)
            {
                zd->parentport = intreq->ir_Window->UserPort;
                zd->parentmask = 1L << zd->parentport->mp_SigBit;
            }

            ObtainSemaphore(&AslBase->ReqListSem);
            reqnode->rn_ReqWindow = zd->iwin;
            ReleaseSemaphore(&AslBase->ReqListSem);

            self = (struct Process *)FindTask(NULL);
            oldwinptr = self->pr_WindowPtr;
            if (oldwinptr != (struct Window *)-1) self->pr_WindowPtr = zd->iwin;

            if (intreq->ir_Flags & IF_POPTOFRONT)
            {
                ULONG ilock = LockIBase(0);
                struct Screen *front = IntuitionBase->FirstScreen;

                UnlockIBase(ilock);
                if (front != zd->iwin->WScreen)
                {
                    ScreenToFront(zd->iwin->WScreen);
                    intreq->ir_Flags |= IF_POPPEDTOFRONT;
                }
            }

            result = ZFREventLoop(zd) ? 1 : 0;

            ObtainSemaphore(&AslBase->ReqListSem);
            reqnode->rn_ReqWindow = NULL;
            ReleaseSemaphore(&AslBase->ReqListSem);

            zd->req->fr_LeftEdge = intreq->ir_LeftEdge = zd->iwin->LeftEdge;
            zd->req->fr_TopEdge  = intreq->ir_TopEdge  = zd->iwin->TopEdge;
            zd->req->fr_Width    = intreq->ir_Width    = zd->iwin->Width;
            zd->req->fr_Height   = intreq->ir_Height   = zd->iwin->Height;

            if (intreq->ir_Flags & IF_POPPEDTOFRONT)
            {
                intreq->ir_Flags &= ~IF_POPPEDTOFRONT;
                ScreenToBack(zd->iwin->WScreen);
            }

            if (oldwinptr != (struct Window *)-1) self->pr_WindowPtr = oldwinptr;

            set(zd->win, MUIA_Window_Open, FALSE);
            zd->iwin = NULL;
        }
    }

    if (zd->app) MUI_DisposeObject(zd->app);
    if (zd->ctxmenu) MUI_DisposeObject(zd->ctxmenu);
    if (zd->placesclass) MUI_DeleteCustomClass(zd->placesclass);
    if (zd->filepool) DeletePool(zd->filepool);
    if (zd->placepool) DeletePool(zd->placepool);

    FreeCommon(ld, AslBase);
    CloseLibrary(mmbase);

    if (result >= 0) SetIoErr(0);

    return result;
}
