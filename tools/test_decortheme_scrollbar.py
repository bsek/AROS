#!/usr/bin/env python3
"""Exercise the real shared scrollbar layout with a bounds-checking host renderer.

No AROS runtime is required. The pixel sink replaces DRenderElement, checks all
source/destination accesses, and makes horizontal and vertical assets transpose
equivalents. Address/undefined-behaviour sanitizers cover the production C code.
"""

from pathlib import Path
import os
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]

HEADER = r"""
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef int32_t LONG, BOOL;
typedef uint32_t ULONG;
typedef int16_t WORD;
#define TRUE 1
#define FALSE 0
#define AROS_LH5(ret,name,a,b,c,d,e,...) ret name(a,b,c,d,e)
#define AROS_LHA(type,name,reg) type name
#define AROS_LIBFUNC_INIT
#define AROS_LIBFUNC_EXIT
struct Rectangle { WORD MinX,MinY,MaxX,MaxY; };
struct DecorImage { ULONG *data; LONG w,h,ok; ULONG subimagescols,subimagesrows; };
struct DecoratorElement {
 struct DecorImage *de_Image;
 LONG de_Type,de_Flags,de_SubImageCols,de_SubImageRows;
 LONG de_SrcOffset,de_SrcSize,de_SrcHeight,de_PadX,de_PadY;
};
struct DecorThemeScreen { struct DecoratorElement dts_Elements[58]; };
struct RastPort { ULONG pixels[96*96]; struct Rectangle allowed; };
static LONG drawcalls;
static LONG DRenderElement(struct DecoratorElement *p,struct RastPort *rp,
 ULONG state,LONG x,LONG y,LONG dw,LONG dh,LONG clip) {
 struct DecorImage *image=p->de_Image;
 BOOL horizontal=dw>0;
 LONG length=horizontal?dw:dh;
 LONG thickness=horizontal?image->h/image->subimagesrows:image->w/image->subimagescols;
 assert(length>0 && p->de_SrcSize>0);
 assert(state < (horizontal?image->subimagesrows:image->subimagescols));
 assert(p->de_SrcOffset>=0 && p->de_SrcOffset+p->de_SrcSize <= (horizontal?image->w/image->subimagescols:image->h/image->subimagesrows));
 for(LONG along=0;along<length;along++) for(LONG cross=0;cross<thickness;cross++) {
  LONG dx=x+(horizontal?along:cross),dy=y+(horizontal?cross:along);
  LONG axis=p->de_SrcOffset+along%p->de_SrcSize;
  LONG sx=horizontal?axis:state*thickness+cross;
  LONG sy=horizontal?state*thickness+cross:axis;
  assert(dx>=rp->allowed.MinX && dx<=rp->allowed.MaxX && dy>=rp->allowed.MinY && dy<=rp->allowed.MaxY);
  assert(sx>=0 && sx<image->w && sy>=0 && sy<image->h);
  rp->pixels[dy*96+dx]=image->data[sy*image->w+sx];
 }
 drawcalls++;
 return horizontal?x+length:y+length;
}
"""

TEST = r"""
static void InitImages(struct DecorThemeScreen *dts,struct DecorImage *images) {
 const LONG starts[]={DECOR_ELEM_VContainerTop,DECOR_ELEM_VKnobTop,DECOR_ELEM_HContainerLeft,DECOR_ELEM_HKnobLeft};
 const LONG offsets[]={0,12,284,0,4,64,75,136};
 const LONG sizes[]={11,272,12,4,54,10,52,4};
 memset(dts,0,sizeof(*dts));
 for(LONG n=0;n<4;n++) {
  BOOL horizontal=n>=2,knob=n%2;
  LONG axis=knob?140:296,states=knob?3:2;
  LONG width=horizontal?axis:13*states,height=horizontal?13*states:axis;
  images[n]=(struct DecorImage){calloc(width*height,sizeof(ULONG)),width,height,TRUE,horizontal?1:states,horizontal?states:1};
  for(LONG state=0;state<states;state++) for(LONG a=0;a<axis;a++) for(LONG cross=0;cross<13;cross++) {
   LONG x=horizontal?a:state*13+cross,y=horizontal?state*13+cross:a;
   images[n].data[y*width+x]=(knob?10000000:0)+(state+1)*100000+a*100+cross;
  }
  for(LONG i=0;i<(knob?5:3);i++) {
   LONG k=knob?i+3:i;
   dts->dts_Elements[starts[n]+i]=(struct DecoratorElement){.de_Image=&images[n],.de_SrcOffset=offsets[k],.de_SrcSize=sizes[k]};
  }
 }
}

int main(void) {
 struct DecorThemeScreen dts,original;
 struct DecorImage images[4];
 struct RastPort vertical,horizontal;
 InitImages(&dts,images);original=dts;
 LONG cases=0;
 for(LONG length=1;length<=80;length++) for(LONG body=1;body<=length;body++) {
  const LONG positions[]={0,(length-body)/2,length-body};
  for(LONG pos=0;pos<3;pos++) for(ULONG state=0;state<4;state++) {
   ULONG flags=((state&1)?DT_SCROLLBAR_ACTIVE:0)|((state&2)?DT_SCROLLBAR_PRESSED:0);
   struct Rectangle vt={3,5,19,5+length-1},vk={3,5+positions[pos],19,5+positions[pos]+body-1};
   struct Rectangle ht={5,3,5+length-1,19},hk={5+positions[pos],3,5+positions[pos]+body-1,19};
   memset(vertical.pixels,0,sizeof(vertical.pixels));vertical.allowed=vt;
   memset(horizontal.pixels,0,sizeof(horizontal.pixels));horizontal.allowed=ht;
   assert(DTDrawScrollbar(&dts,&vertical,&vt,&vk,flags));
   assert(DTDrawScrollbar(&dts,&horizontal,&ht,&hk,flags|DT_SCROLLBAR_HORIZONTAL));
   for(LONG y=0;y<96;y++) for(LONG x=0;x<96;x++)
    assert(vertical.pixels[y*96+x]==horizontal.pixels[x*96+y]);
   cases++;
  }
 }
 assert(!memcmp(&dts,&original,sizeof(dts)));
 struct Rectangle track={3,5,19,64},knob={3,10,19,30};
 vertical.allowed=track;
 assert(DTDrawScrollbar(&dts,&vertical,&track,NULL,DT_SCROLLBAR_ACTIVE));
 knob.MinY=-5;knob.MaxY=95;
 assert(DTDrawScrollbar(&dts,&vertical,&track,&knob,DT_SCROLLBAR_ACTIVE));
 drawcalls=0;
 track.MaxX=track.MinX+11;
 assert(!DTDrawScrollbar(&dts,&vertical,&track,NULL,0) && drawcalls==0);
 track.MaxX=19;
 images[0].ok=FALSE;
 assert(!DTDrawScrollbar(&dts,&vertical,&track,NULL,0) && drawcalls==0);
 images[0].ok=TRUE;
 dts.dts_Elements[DECOR_ELEM_VContainerTile].de_SrcSize=0;
 assert(!DTDrawScrollbar(&dts,&vertical,&track,NULL,0) && drawcalls==0);
 dts=original;
 /* Themes without end caps or grip still render their repeatable middle. */
 dts.dts_Elements[DECOR_ELEM_VKnobTop].de_SrcSize=0;
 dts.dts_Elements[DECOR_ELEM_VKnobBottom].de_SrcSize=0;
 dts.dts_Elements[DECOR_ELEM_VKnobGripper].de_SrcSize=0;
 assert(DTDrawScrollbar(&dts,&vertical,&track,&knob,DT_SCROLLBAR_ACTIVE));
 for(LONG i=0;i<4;i++)free(images[i].data);
 printf("PASS: %d geometry/state pairs; short caps, omitted grips, native thickness, clipping, invalid assets and immutable descriptors.\n",cases);
 return 0;
}
"""


def main():
    public = (ROOT / "workbench/libs/decortheme/decortheme.h").read_text()
    constants = "\n".join(
        line for line in public.splitlines()
        if re.match(r"#define (DECOR_ELEM_|DT_SCROLLBAR_)", line)
    )
    with tempfile.TemporaryDirectory(prefix="aros-scrollbar-test-") as directory:
        work = Path(directory)
        for name in ("aros/libcall.h", "proto/decorator.h", "libraries/decortheme.h"):
            path = work / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("")
        source = ROOT / "workbench/libs/decortheme/scrollbar.c"
        harness = work / "test.c"
        harness.write_text(HEADER + constants + f'\n#include "{source}"\n' + TEST)
        executable = work / "test"
        subprocess.run([
            os.environ.get("CC", "cc"), "-std=c99", "-O1", "-g",
            "-fsanitize=address,undefined", f"-I{work}", str(harness), "-o", str(executable),
        ], check=True)
        subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    main()
