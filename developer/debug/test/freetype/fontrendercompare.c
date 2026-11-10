/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Direct FreeType rendering comparison.  This program deliberately avoids
    diskfont.library's glyph renderer so that candidate FreeType settings can
    be evaluated before changing library code.

    Usage: FontRenderCompare [fontfile [dpi]]

    Cursor left/right changes the coverage contrast of the recommended rows.
    The rows below "Recommended" vary only how coverage is blended.
    S writes RAM:FontRenderCompare.ppm.  Escape or the close gadget exits.
*/

#include <exec/memory.h>
#include <dos/dos.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <cybergraphx/cybergraphics.h>

#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/cybergraphics.h>
#include <proto/freetype2.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WIDTH       1120
#define MAX_HEIGHT       720
#define MIN_WIDTH        760
#define MIN_HEIGHT       620
#define PROFILE_COUNT      9

#define RAWKEY_LEFT      0x4f
#define RAWKEY_RIGHT     0x4e
#define VANILLA_ESCAPE   0x1b

/* How coverage is blended with the background */
#define BLEND_SRGB         0    /* as hidd.gfx PutAlphaTemplate does today */
#define BLEND_LINEAR       1    /* in linear light, sRGB transfer curve */
#define BLEND_GAMMA143     2    /* in gamma 1.43 space, a common compromise */

struct RenderProfile
{
    CONST_STRPTR name;
    FT_Int32 load_flags;
    FT_Render_Mode render_mode;
    BOOL contrast;
    UBYTE blend;
    BOOL darken;    /* autofitter stem darkening */
};

static const struct RenderProfile profiles[PROFILE_COUNT] =
{
    {
        "Recommended: auto light + contrast",
        FT_LOAD_DEFAULT | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT,
        FT_RENDER_MODE_NORMAL,
        TRUE, BLEND_SRGB, FALSE
    },
    {
        "Recommended, linear blend",
        FT_LOAD_DEFAULT | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT,
        FT_RENDER_MODE_NORMAL,
        TRUE, BLEND_LINEAR, FALSE
    },
    {
        "Recommended, linear + stem darkening",
        FT_LOAD_DEFAULT | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT,
        FT_RENDER_MODE_NORMAL,
        TRUE, BLEND_LINEAR, TRUE
    },
    {
        "Recommended, gamma 1.43 blend",
        FT_LOAD_DEFAULT | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT,
        FT_RENDER_MODE_NORMAL,
        TRUE, BLEND_GAMMA143, FALSE
    },
    {
        "Auto light (raw coverage)",
        FT_LOAD_DEFAULT | FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_LIGHT,
        FT_RENDER_MODE_NORMAL,
        FALSE, BLEND_SRGB, FALSE
    },
    {
        "Native normal",
        FT_LOAD_DEFAULT | FT_LOAD_TARGET_NORMAL,
        FT_RENDER_MODE_NORMAL,
        FALSE, BLEND_SRGB, FALSE
    },
    {
        "Current-like: native, outlines only",
        FT_LOAD_DEFAULT | FT_LOAD_TARGET_NORMAL | FT_LOAD_NO_BITMAP,
        FT_RENDER_MODE_NORMAL,
        FALSE, BLEND_SRGB, FALSE
    },
    {
        "Unhinted grayscale",
        FT_LOAD_DEFAULT | FT_LOAD_NO_HINTING | FT_LOAD_NO_AUTOHINT,
        FT_RENDER_MODE_NORMAL,
        FALSE, BLEND_SRGB, FALSE
    },
    {
        "Monochrome",
        FT_LOAD_DEFAULT | FT_LOAD_TARGET_MONO | FT_LOAD_MONOCHROME,
        FT_RENDER_MODE_MONO,
        FALSE, BLEND_SRGB, FALSE
    }
};

struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *CyberGfxBase;
struct Library *FreeType2Base;

static struct Screen *screen;
static struct Window *window;
static FT_Library ft_library;
static FT_Face ft_face;
static UBYTE *canvas;
static LONG canvas_width;
static LONG canvas_height;
static LONG dpi = 96;
static LONG contrast_percent = 112;
static CONST_STRPTR font_name;

static void close_all(void)
{
    if (ft_face)
        FT_Done_Face(ft_face);
    if (ft_library)
        FT_Done_FreeType(ft_library);
    if (window)
        CloseWindow(window);
    if (screen)
        UnlockPubScreen(NULL, screen);
    if (canvas)
        FreeVec(canvas);
    if (FreeType2Base)
        CloseLibrary(FreeType2Base);
    if (CyberGfxBase)
        CloseLibrary(CyberGfxBase);
    if (GfxBase)
        CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase)
        CloseLibrary((struct Library *)IntuitionBase);
}

static int fail(CONST_STRPTR message)
{
    printf("FontRenderCompare: %s\n", message);
    close_all();
    return RETURN_FAIL;
}

static UBYTE *pixel_at(LONG x, LONG y)
{
    return canvas + ((y * canvas_width + x) * 4);
}

static void put_pixel(LONG x, LONG y, ULONG rgb)
{
    UBYTE *p;

    if (x < 0 || y < 0 || x >= canvas_width || y >= canvas_height)
        return;

    p = pixel_at(x, y);
    p[0] = 255;
    p[1] = (rgb >> 16) & 0xff;
    p[2] = (rgb >> 8) & 0xff;
    p[3] = rgb & 0xff;
}

static void fill_rect(LONG x, LONG y, LONG width, LONG height, ULONG rgb)
{
    LONG xx, yy;

    if (x < 0)
    {
        width += x;
        x = 0;
    }
    if (y < 0)
    {
        height += y;
        y = 0;
    }
    if (x + width > canvas_width)
        width = canvas_width - x;
    if (y + height > canvas_height)
        height = canvas_height - y;
    if (width <= 0 || height <= 0)
        return;

    for (yy = y; yy < y + height; yy++)
    {
        UBYTE *p = pixel_at(x, yy);

        for (xx = 0; xx < width; xx++)
        {
            p[0] = 255;
            p[1] = (rgb >> 16) & 0xff;
            p[2] = (rgb >> 8) & 0xff;
            p[3] = rgb & 0xff;
            p += 4;
        }
    }
}

static void frame_rect(LONG x, LONG y, LONG width, LONG height, ULONG rgb)
{
    LONG n;

    for (n = 0; n < width; n++)
    {
        put_pixel(x + n, y, rgb);
        put_pixel(x + n, y + height - 1, rgb);
    }
    for (n = 1; n < height - 1; n++)
    {
        put_pixel(x, y + n, rgb);
        put_pixel(x + width - 1, y + n, rgb);
    }
}

static UBYTE apply_contrast(UBYTE coverage)
{
    LONG value;

    value = 128 + (((LONG)coverage - 128) * contrast_percent) / 100;
    if (value < 0)
        value = 0;
    if (value > 255)
        value = 255;
    return (UBYTE)value;
}

static double to_linear(UBYTE value, UBYTE blend)
{
    double c = value / 255.0;

    if (blend == BLEND_GAMMA143)
        return pow(c, 1.43);
    return (c <= 0.04045) ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static UBYTE from_linear(double c, UBYTE blend)
{
    if (blend == BLEND_GAMMA143)
        c = pow(c, 1.0 / 1.43);
    else
        c = (c <= 0.0031308) ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
    return (UBYTE)(c * 255.0 + 0.5);
}

static void blend_pixel(LONG x, LONG y, ULONG rgb, UBYTE coverage, UBYTE blend)
{
    UBYTE *p;
    ULONG inverse;
    UBYTE fg[3];
    LONG c;

    if (!coverage || x < 0 || y < 0 || x >= canvas_width || y >= canvas_height)
        return;

    p = pixel_at(x, y);
    inverse = 255 - coverage;
    fg[0] = (rgb >> 16) & 0xff;
    fg[1] = (rgb >> 8) & 0xff;
    fg[2] = rgb & 0xff;

    for (c = 0; c < 3; c++)
    {
        if (blend == BLEND_SRGB)
        {
            p[c + 1] = (UBYTE)((fg[c] * coverage + p[c + 1] * inverse + 127) / 255);
        }
        else
        {
            double a = coverage / 255.0;
            double d = to_linear(p[c + 1], blend);

            p[c + 1] = from_linear(d + (to_linear(fg[c], blend) - d) * a, blend);
        }
    }
}

static FT_ULong next_utf8(CONST_STRPTR *text)
{
    const UBYTE *s = (const UBYTE *)*text;
    FT_ULong code;

    if (s[0] < 0x80)
    {
        *text += 1;
        return s[0];
    }
    if ((s[0] & 0xe0) == 0xc0 && (s[1] & 0xc0) == 0x80)
    {
        code = ((FT_ULong)(s[0] & 0x1f) << 6) | (s[1] & 0x3f);
        *text += 2;
        return code;
    }
    if ((s[0] & 0xf0) == 0xe0 && (s[1] & 0xc0) == 0x80 &&
        (s[2] & 0xc0) == 0x80)
    {
        code = ((FT_ULong)(s[0] & 0x0f) << 12) |
               ((FT_ULong)(s[1] & 0x3f) << 6) | (s[2] & 0x3f);
        *text += 3;
        return code;
    }
    if ((s[0] & 0xf8) == 0xf0 && (s[1] & 0xc0) == 0x80 &&
        (s[2] & 0xc0) == 0x80 && (s[3] & 0xc0) == 0x80)
    {
        code = ((FT_ULong)(s[0] & 0x07) << 18) |
               ((FT_ULong)(s[1] & 0x3f) << 12) |
               ((FT_ULong)(s[2] & 0x3f) << 6) | (s[3] & 0x3f);
        *text += 4;
        return code;
    }

    *text += 1;
    return 0xfffd;
}

static void draw_bitmap(const FT_Bitmap *bitmap, LONG x, LONG y, ULONG rgb,
                        BOOL use_contrast, UBYTE blend)
{
    LONG row, column;

    for (row = 0; row < (LONG)bitmap->rows; row++)
    {
        const UBYTE *source;

        if (bitmap->pitch >= 0)
            source = bitmap->buffer + row * bitmap->pitch;
        else
            source = bitmap->buffer + (bitmap->rows - 1 - row) * -bitmap->pitch;

        for (column = 0; column < (LONG)bitmap->width; column++)
        {
            UBYTE coverage = 0;

            if (bitmap->pixel_mode == FT_PIXEL_MODE_GRAY)
            {
                coverage = source[column];
                if (bitmap->num_grays > 1 && bitmap->num_grays != 256)
                    coverage = (UBYTE)(((ULONG)coverage * 255) /
                                       (bitmap->num_grays - 1));
            }
            else if (bitmap->pixel_mode == FT_PIXEL_MODE_MONO)
            {
                if (source[column >> 3] & (0x80 >> (column & 7)))
                    coverage = 255;
            }

            if (use_contrast)
                coverage = apply_contrast(coverage);
            blend_pixel(x + column, y + row, rgb, coverage, blend);
        }
    }
}

static BOOL draw_text(CONST_STRPTR text, LONG x, LONG baseline, LONG point_size,
                      ULONG rgb, const struct RenderProfile *profile)
{
    FT_UInt previous = 0;
    FT_Pos pen = (FT_Pos)x << 6;
    FT_Error error;
    FT_Bool no_darkening = !profile->darken;

    FT_Property_Set(ft_library, "autofitter", "no-stem-darkening", &no_darkening);

    error = FT_Set_Char_Size(ft_face, 0, point_size * 64, dpi, dpi);
    if (error)
        return FALSE;

    while (*text)
    {
        FT_ULong code = next_utf8(&text);
        FT_UInt glyph = FT_Get_Char_Index(ft_face, code);
        FT_Vector kerning;

        if (previous && glyph && FT_HAS_KERNING(ft_face))
        {
            if (!FT_Get_Kerning(ft_face, previous, glyph, FT_KERNING_DEFAULT,
                                &kerning))
                pen += kerning.x;
        }

        error = FT_Load_Glyph(ft_face, glyph, profile->load_flags);
        if (!error)
            error = FT_Render_Glyph(ft_face->glyph, profile->render_mode);
        if (!error)
        {
            LONG draw_x = (LONG)(pen >> 6) + ft_face->glyph->bitmap_left;
            LONG draw_y = baseline - ft_face->glyph->bitmap_top;

            draw_bitmap(&ft_face->glyph->bitmap, draw_x, draw_y, rgb,
                        profile->contrast, profile->blend);
            pen += ft_face->glyph->advance.x;
        }

        previous = glyph;
    }

    return TRUE;
}

static void render_comparison(void)
{
    static const char sample1[] = "11 pt: Hamburgefonts AV 012345";
    static const char sample2[] =
        "14 pt: Bl\303\245b\303\246rgr\303\270t p\303\245 \303\270ya, \303\246rlig";
    char title[160];
    LONG top = 82;
    LONG row_height = (canvas_height - top - 16) / PROFILE_COUNT;
    LONG content_left = 220;
    LONG gap = 12;
    LONG panel_width = (canvas_width - content_left - gap - 18) / 2;
    LONG dark_left = content_left + panel_width + gap;
    LONG index;

    fill_rect(0, 0, canvas_width, canvas_height, 0xe8edf2);

    snprintf(title, sizeof(title),
             "Direct FreeType comparison - %d dpi - recommended contrast %d%%",
             dpi, contrast_percent);
    draw_text(title, 18, 27, 14, 0x172534, &profiles[0]);
    draw_text(font_name, 18, 49, 9, 0x41566a, &profiles[0]);
    draw_text("Left/right: contrast    S: save RAM:FontRenderCompare.ppm    Esc: close",
              18, 69, 9, 0x41566a, &profiles[0]);

    for (index = 0; index < PROFILE_COUNT; index++)
    {
        const struct RenderProfile *profile = &profiles[index];
        LONG y = top + index * row_height;
        LONG panel_height = row_height - 8;
        LONG baseline1 = y + panel_height / 2 - 4;
        LONG baseline2 = y + panel_height - 10;
        ULONG row_color = (index == 0) ? 0xdcecf8 :
                          ((index & 1) ? 0xe2e7ec : 0xe8edf2);

        fill_rect(8, y, canvas_width - 16, panel_height, row_color);
        if (index == 0)
            frame_rect(8, y, canvas_width - 16, panel_height, 0x4c91c7);

        fill_rect(content_left, y + 5, panel_width, panel_height - 10, 0xf7f9fb);
        fill_rect(dark_left, y + 5, panel_width, panel_height - 10, 0x263746);
        frame_rect(content_left, y + 5, panel_width, panel_height - 10, 0xaebac5);
        frame_rect(dark_left, y + 5, panel_width, panel_height - 10, 0x657686);

        draw_text(profile->name, 18, y + panel_height / 2 + 4, 9,
                  0x243647, &profiles[0]);
        draw_text(sample1, content_left + 10, baseline1, 11, 0x172534, profile);
        draw_text(sample2, content_left + 10, baseline2, 14, 0x172534, profile);
        draw_text(sample1, dark_left + 10, baseline1, 11, 0xf2f6f9, profile);
        draw_text(sample2, dark_left + 10, baseline2, 14, 0xf2f6f9, profile);
    }
}

static void show_canvas(void)
{
    WritePixelArray(canvas, 0, 0, canvas_width * 4, window->RPort,
                    window->BorderLeft, window->BorderTop,
                    canvas_width, canvas_height, RECTFMT_ARGB);
}

static BOOL save_ppm(CONST_STRPTR filename)
{
    FILE *file;
    UBYTE *row;
    LONG x, y;

    file = fopen(filename, "wb");
    if (!file)
        return FALSE;

    row = AllocVec(canvas_width * 3, MEMF_ANY);
    if (!row)
    {
        fclose(file);
        return FALSE;
    }

    fprintf(file, "P6\n%d %d\n255\n", canvas_width, canvas_height);
    for (y = 0; y < canvas_height; y++)
    {
        for (x = 0; x < canvas_width; x++)
        {
            const UBYTE *source = pixel_at(x, y);
            row[x * 3 + 0] = source[1];
            row[x * 3 + 1] = source[2];
            row[x * 3 + 2] = source[3];
        }
        fwrite(row, 1, canvas_width * 3, file);
    }

    FreeVec(row);
    fclose(file);
    return TRUE;
}

static BOOL open_font(CONST_STRPTR requested)
{
    static const CONST_STRPTR defaults[] =
    {
        "Fonts:TrueType/OpenSans-Regular.ttf",
        "Fonts:TrueType/WorkSans-Regular.ttf",
        "Fonts:TrueType/VeraSans.ttf"
    };
    ULONG index;

    if (requested)
    {
        if (!FT_New_Face(ft_library, requested, 0, &ft_face))
        {
            font_name = requested;
            return TRUE;
        }
        return FALSE;
    }

    for (index = 0; index < sizeof(defaults) / sizeof(defaults[0]); index++)
    {
        if (!FT_New_Face(ft_library, defaults[index], 0, &ft_face))
        {
            font_name = defaults[index];
            return TRUE;
        }
    }
    return FALSE;
}

int main(int argc, char **argv)
{
    struct IntuiMessage *message;
    BOOL done = FALSE;

    if (argc > 2)
    {
        dpi = atol(argv[2]);
        if (dpi < 50 || dpi > 300)
            return fail("DPI must be between 50 and 300");
    }

    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 39);
    GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 39);
    CyberGfxBase = OpenLibrary("cybergraphics.library", 0);
    FreeType2Base = OpenLibrary("freetype2.library", 7);
    if (!IntuitionBase || !GfxBase || !CyberGfxBase || !FreeType2Base)
        return fail("could not open required libraries");

    if (FT_Init_FreeType(&ft_library))
        return fail("FT_Init_FreeType failed");
    if (!open_font(argc > 1 ? argv[1] : NULL))
        return fail("could not open the requested font or a default font");
    if (FT_Select_Charmap(ft_face, FT_ENCODING_UNICODE))
        printf("FontRenderCompare: font has no Unicode charmap; using its default\n");

    screen = LockPubScreen(NULL);
    if (!screen)
        return fail("could not lock the public screen");

    canvas_width = screen->Width - 48;
    canvas_height = screen->Height - 80;
    if (canvas_width > MAX_WIDTH)
        canvas_width = MAX_WIDTH;
    if (canvas_height > MAX_HEIGHT)
        canvas_height = MAX_HEIGHT;
    if (canvas_width < MIN_WIDTH || canvas_height < MIN_HEIGHT)
        return fail("the public screen must be at least 808x700");

    canvas = AllocVec(canvas_width * canvas_height * 4, MEMF_ANY);
    if (!canvas)
        return fail("could not allocate the comparison canvas");

    window = OpenWindowTags(NULL,
        WA_CustomScreen, (IPTR)screen,
        WA_InnerWidth, canvas_width,
        WA_InnerHeight, canvas_height,
        WA_Title, (IPTR)"FontRenderCompare - direct FreeType output",
        WA_Activate, TRUE,
        WA_CloseGadget, TRUE,
        WA_DepthGadget, TRUE,
        WA_DragBar, TRUE,
        WA_AutoAdjust, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_RAWKEY | IDCMP_VANILLAKEY |
                  IDCMP_REFRESHWINDOW,
        TAG_DONE);
    if (!window)
        return fail("could not open the comparison window");

    render_comparison();
    show_canvas();

    while (!done)
    {
        WaitPort(window->UserPort);
        while ((message = (struct IntuiMessage *)GetMsg(window->UserPort)))
        {
            ULONG message_class = message->Class;
            UWORD code = message->Code;

            ReplyMsg((struct Message *)message);

            if (message_class == IDCMP_CLOSEWINDOW)
                done = TRUE;
            else if (message_class == IDCMP_REFRESHWINDOW)
            {
                BeginRefresh(window);
                show_canvas();
                EndRefresh(window, TRUE);
            }
            else if (message_class == IDCMP_RAWKEY)
            {
                if (code == RAWKEY_LEFT && contrast_percent > 100)
                {
                    contrast_percent -= 2;
                    render_comparison();
                    show_canvas();
                }
                else if (code == RAWKEY_RIGHT && contrast_percent < 140)
                {
                    contrast_percent += 2;
                    render_comparison();
                    show_canvas();
                }
            }
            else if (message_class == IDCMP_VANILLAKEY && code == VANILLA_ESCAPE)
            {
                /* With IDCMP_VANILLAKEY set, Escape arrives here, not as RAWKEY */
                done = TRUE;
            }
            else if (message_class == IDCMP_VANILLAKEY &&
                     (code == 's' || code == 'S'))
            {
                if (save_ppm("RAM:FontRenderCompare.ppm"))
                    printf("Wrote RAM:FontRenderCompare.ppm\n");
                else
                    printf("Could not write RAM:FontRenderCompare.ppm\n");
            }
        }
    }

    close_all();
    return RETURN_OK;
}
