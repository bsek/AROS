#!/usr/bin/env python3
"""Compare real Zune frame layout insets with the pixels its renderer draws.

Extracts production functions and the builtin descriptor table, substitutes
graphics calls with a bounds-checking raster, and runs with ASan/UBSan.
"""

from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MUI = ROOT / "workbench/libs/muimaster"


def function(source, name):
    match = re.search(r"\b" + name + r"\s*\([^;]*?\)\s*\{", source, re.S)
    if not match:
        raise AssertionError(f"Function not found: {name}")
    start = source.rfind("\n", 0, match.start()) + 1
    # Include return types on the previous line.
    if source[start:match.start()].strip() == "":
        start = source.rfind("\n", 0, start - 1) + 1
    brace = source.index("{", match.start())
    end, depth = brace + 1, 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


def declaration(source, begin, end):
    start = source.index(begin)
    return source[start:source.index(end, start) + len(end)]


def main():
    frame = (MUI / "frame.c").read_text()
    header = (MUI / "frame.h").read_text()
    area = (MUI / "classes/area.c").read_text()
    table = declaration(frame, "static const struct ZuneFrameGfx __builtinFrameGfx[]", "\n};")
    rounded = {"frame_rounded_up_draw", "frame_rounded_down_draw"}
    aliases = "\n".join(
        f"#define {name} unused_draw"
        for name in sorted(set(re.findall(r"\{(frame_\w+)", table)) - rounded)
    )
    prefix = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned short UWORD;
typedef unsigned char UBYTE;
typedef unsigned long ULONG;
typedef int BOOL;
typedef int MPen;
typedef void Object;
#define FALSE 0
#define TRUE 1
#define MADF_FRAMEPHANTOM 1
enum { MPEN_SHINE, MPEN_HALFSHINE, MPEN_BACKGROUND, MPEN_HALFSHADOW };
struct dt_frame_image { UWORD border_radius, frame_width; };
struct RastPort { unsigned pen, pixels[128][128]; };
struct MUI_RenderInfo {
    struct RastPort *mri_RastPort;
    ULONG mri_Pens[8];
    struct dt_frame_image *mri_FrameImage[16];
};
#define muiRenderInfo(obj) ((struct MUI_RenderInfo *)(obj))
struct MUI_AreaData {
    int mad_InnerLeft, mad_InnerRight, mad_InnerTop, mad_InnerBottom;
    int mad_TitleHeightAdd, mad_addleft, mad_addtop;
    int mad_subwidth, mad_subheight, mad_Flags;
};
static void SetAPen(struct RastPort *rp, ULONG pen) { rp->pen = pen; }
static void WritePixel(struct RastPort *rp, int x, int y) {
    assert(x >= 0 && x < 128 && y >= 0 && y < 128);
    rp->pixels[y][x] = rp->pen;
}
static void RectFill(struct RastPort *rp, int l, int t, int r, int b) {
    assert(l <= r && t <= b);
    for (int y = t; y <= b; y++)
        for (int x = l; x <= r; x++) WritePixel(rp, x, y);
}
"""
    types = "\n".join([
        declaration(header, "typedef enum", "} FrameSpecType;"),
        declaration(header, "struct MUI_FrameSpec_intern\n{", "\n};"),
        declaration(header, "typedef void (*ZFDrawFunc)", ");"),
        declaration(header, "struct ZuneFrameGfx\n{", "\n};"),
    ])
    noop = """
static void unused_draw(struct dt_frame_image *fi, struct MUI_RenderInfo *mri,
    int gl, int gt, int gw, int gh, int l, int t, int w, int h) {}
"""
    names = ["draw_smooth_corner", "fill_corner_connections", "frame_rounded_draw",
             "frame_rounded_up_draw", "frame_rounded_down_draw"]
    production = "\n".join(function(frame, name) for name in names)
    lookup = "\n".join(function(frame, name) for name in [
        "zune_zframe_get_with_state", "zune_zframe_get", "zune_frame_prepare_for_drawing"])
    test = r"""
int main(void) {
    struct RastPort rp;
    struct MUI_RenderInfo mri = { .mri_RastPort = &rp, .mri_Pens = {1,2,3,4} };
    struct ZuneFrameGfx original[sizeof(__builtinFrameGfx)/sizeof(__builtinFrameGfx[0])];
    memcpy(original, __builtinFrameGfx, sizeof(original));
    unsigned cases = 0;
    for (int state = 0; state < 2; state++)
    for (int width_case = 0; width_case < 16; width_case++)
    for (int radius = 0; radius <= 15; radius++) {
        int width = (width_case + 1) % 16;
        struct MUI_FrameSpec_intern spec = {
            .type=FST_ROUNDED, .state=state, .border_width=width, .border_radius=radius
        };
        struct ZuneFrameGfx storage, nested_storage;
        const struct ZuneFrameGfx *gfx = zune_zframe_get(&mri, &spec, &storage);
        struct dt_frame_image image;
        struct dt_frame_image *draw = zune_frame_prepare_for_drawing(gfx, &spec, &image);
        int thickness = width ? width : 1;
        assert(gfx->border_width == thickness && draw->frame_width == thickness);
        assert(draw->border_radius == radius);
        memset(&rp, 0, sizeof(rp));
        gfx->draw(draw, &mri, 4,6,100,90, 4,6,100,90);
        for (int d = 0; d <= 16; d++) {
            int expected = d < thickness;
            assert(!!rp.pixels[6+d][54] == expected);
            assert(!!rp.pixels[95-d][54] == expected);
            assert(!!rp.pixels[51][4+d] == expected);
            assert(!!rp.pixels[51][103-d] == expected);
        }
        for (int padding = 0; padding <= 4; padding++) {
            struct MUI_AreaData data = {
                .mad_InnerLeft=padding, .mad_InnerRight=padding,
                .mad_InnerTop=padding, .mad_InnerBottom=padding
            };
            area_update_msizes(&mri, &data, &spec, gfx);
            assert(data.mad_addtop == thickness + padding);
            assert(data.mad_addleft == thickness + padding);
            assert(data.mad_subheight == 2*(thickness + padding));
            assert(data.mad_subwidth == 2*(thickness + padding));
            if (!padding) {
                /* Content immediately follows the last painted border pixel. */
                assert(rp.pixels[6+data.mad_addtop-1][54]);
                assert(!rp.pixels[6+data.mad_addtop][54]);
                assert(rp.pixels[51][4+data.mad_addleft-1]);
                assert(!rp.pixels[51][4+data.mad_addleft]);
            }
            cases++;
        }
        assert(gfx->border_radius == radius);
        /* Nested frame lookups cannot overwrite a caller's descriptor. */
        struct ZuneFrameGfx saved = *gfx;
        struct MUI_FrameSpec_intern other = spec;
        other.border_width = 7; other.border_radius = 9;
        zune_zframe_get_with_state(&mri, &other, state^1, &nested_storage);
        assert(!memcmp(gfx, &saved, sizeof(saved)));
        draw = zune_frame_prepare_for_drawing(gfx, NULL, &image);
        assert(draw->frame_width == thickness && draw->border_radius == radius);
    }
    for (int type = 0; type < FST_CUSTOM1; type++) if (type != FST_ROUNDED) {
        for (int state = 0; state < 2; state++) {
            struct MUI_FrameSpec_intern spec = {.type=type, .state=state};
            struct ZuneFrameGfx storage;
            assert(zune_zframe_get(&mri, &spec, &storage) == &__builtinFrameGfx[2*type+state]);
        }
    }
    assert(!memcmp(original, __builtinFrameGfx, sizeof(original)));
    printf("Passed %u frame layout/raster cases, both states, square and rounded corners.\n", cases);
    return 0;
}
"""
    with tempfile.TemporaryDirectory(prefix="zune-frame-geometry-") as directory:
        source = Path(directory) / "test.c"
        binary = Path(directory) / "test"
        source.write_text("\n".join([prefix, types, noop, aliases, production, table, lookup,
            function(area, "area_update_msizes"), test]))
        subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-g", "-O1",
                        "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                        str(source), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    main()
