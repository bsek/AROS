# BCM2712 display pipeline — implementation specification

Target: full display ownership on Raspberry Pi 5 / 500 / 500+ (BCM2712 C0 and D0),
i.e. real modesetting — AROS programs the HVS compositor, the pixelvalve timing
generator, the HDMI controller and the HDMI PHY PLL itself, and the VideoCore
firmware is only used to read back its boot state.

This is a hardware description. It records register offsets, bit layouts and the
ordering constraints the hardware imposes. It deliberately contains no code
structure, no function decomposition and no verbatim data tables from any
existing driver. Where the only available source of a value is an authored
constant table, this document says so and tells you how to obtain the value from
your own board instead.


## 0. Status of the existing AROS work

`vcgfx` already owns the Pi 5 display list (see `vcgfx_hvs6.c`). That work was
done by dumping firmware-programmed registers, and it got a lot right but three
decodings wrong. Fix these before building on top — section 5.3 has the detail.

| Current AROS belief | Reality |
|---|---|
| Entry word `[5]` is a "scratch pointer" that must point at some valid <4 GB region | It is **PTR0**: a control word holding the *UPM prefetch-buffer descriptor* plus the top 8 bits of a 40-bit source address |
| Entry word `[6]` is PTR0, the 32-bit physical framebuffer address | It is **PTR1**, the *low* 32 bits of the address. With PTR0 bits 7:0 you get 40-bit reach — **the `MEMF_31BIT` restriction is unnecessary** |
| CTL0 bits 29:24 = "entry size in bytes (32)" | It is **NEXT**: the word offset from this entry to the next one. 32 is the firmware's slot stride, not the entry length |
| Word `[2]` unknown ("alpha/mode, inherit verbatim") | It is **CTL2**: alpha mode, premultiply, mix, fixed alpha value, CSC select |
| Per-pixel alpha impossible on an HVS6 plane (cursor is an opaque box) | Alpha is gated by **CTL0 bits 19:18** on 2712-D0. The firmware's fb entry has them set to 3 = fixed alpha; the cursor inherited that. Clear them |
| Scaled-plane layout unknown | A scaled entry inserts **POS1** between CTL2 and POS2, clears CTL0 bit 15 (UNITY), sets the SCL mode fields, and appends LBM base + filter phase words |

Everything else the dumps established — dlist RAM at `+0x4000`, 0xb0b0b0b0 fill,
POS0 = `y<<16 | x`, POS2 = `(h-1)<<16 | (w-1)`, CTL0 bits 14:13 = channel order,
bit 30 = VALID, bit 31 = END, latching at frame start — is confirmed correct.


## 1. Address map

All offsets are relative to AROS's `periiobase`, which on BCM2712 is bus
`0x7C000000` (CPU `0x10_7C000000`). Every block below is already inside the
existing `/soc` Device-memory mapping; no new MMU work is needed. Do **not**
map any of this Normal-NC — see `project_aros_aarch64_raspi_mmio_device_memory`.

| Block | Offset | Size | Notes |
|---|---|---|---|
| Mailbox | `+0x013880` | 0x40 | **not** `+0xB880` as on 2708/2711 |
| Pixelvalve 0 | `+0x410000` | 0x100 | drives HDMI0, GIC SPI 101 → AROS IRQ 133 |
| Pixelvalve 1 | `+0x411000` | 0x100 | drives HDMI1, GIC SPI 110 → AROS IRQ 142 |
| MOP | `+0x500000` | 0x28 | writeback ("txp"), not a timing generator |
| MOPLET | `+0x501000` | 0x20 | writeback, not a timing generator |
| disp L2 intc | `+0x502000` | 0x30 | GIC SPI 97; muxes HVS ch0/1/2 EOF (inputs 2, 9, 16) and MOP/MOPLET (1, 0) |
| HVS | `+0x580000` | 0x1a000 | SCALER6 / SCALER6D |
| DVP clock+reset | `+0x700000` | 0x10 | |
| HDMI0 `csc` | `+0x700100` | 0x80 | |
| HDMI1 `csc` | `+0x700180` | 0x80 | |
| HDMI0 `dvp` | `+0x701000` | 0x200 | |
| HDMI0 `hdmi` | `+0x701400` | 0x300 | main controller block |
| HDMI0 `phy` | `+0x701d00` | 0x300 | |
| HDMI0 `rm` | `+0x702000` | 0x80 | rate manager |
| HDMI0 `packet` | `+0x703800` | 0x200 | infoframe RAM |
| HDMI0 `metadata`| `+0x704000` | 0x800 | |
| HDMI1 `dvp` | `+0x706000` | 0x200 | |
| HDMI1 `hdmi` | `+0x706400` | 0x300 | |
| HDMI1 `phy` | `+0x706d00` | 0x300 | |
| HDMI1 `rm` | `+0x707000` | 0x80 | |
| HDMI1 `packet` | `+0x708800` | 0x200 | |
| HDMI1 `metadata`| `+0x709000` | 0x800 | |
| `hd` (shared) | `+0x720000` | 0x100 | **one block shared by both HDMI ports** |
| DDC0 (I²C) | `+0x1508200` | 0x58 | Broadcom STB I²C, not Designware |
| DDC1 (I²C) | `+0x1508280` | 0x58 | |
| bsc L2 intc | `+0x1508380` | 0x10 | GIC SPI 242, demuxes DDC0=1, DDC1=2 |
| AON L2 intc | `+0x1510600` | 0x30 | GIC SPI 239 |
| HDMI0 `cec` | `+0x1510800` | 0x100 | |
| HDMI1 `cec` | `+0x1511000` | 0x100 | |
| HVS IOMMU | abs `0x10_00005200` | | control reads 0 = **disabled**; addresses are physical |

AON L2 interrupt inputs: HDMI0 hotplug-connected = 7, hotplug-removed = 8;
HDMI1 = 14 and 15. (CEC uses 1/2/3 and 11/12/13.)

The HVS register window is **not contiguous**. `+0x0800` and `+0x8e00` take a
fatal SError on read. Known-good: `+0x0000..+0x0800` and `+0x4000..+0x8e00`.
Keep the existing `rd_safe` barriers — they turn an imprecise abort into a
precise one.


## 2. Chip revision: C0 vs D0

Read `SCALER6_VERSION` at HVS `+0x000`, bits 7:0:

* `0x53` → 2712 **C0** (Pi 5 launch silicon)
* `0x54` → 2712 **D0** (later Pi 5, Pi 500, Pi 500+, CM5)

This selects the **HVS per-channel register layout** and two plane-entry
semantics. It does *not* change the pixelvalve or HDMI blocks. Do not use the
HVS ID word at `+0x0fc` (`0x64647276`) to discriminate — it is identical on
2711, 2712 C0 and 2712 D0.

The AROS dumps from a Pi 500+ show the per-channel bank at `+0x100` with a
0x40 stride, which is the **D0** layout. Implement D0 first; C0 support is a
second register-offset table over the same sequences.


## 3. Clocks and resets

There is **no pixel clock in the clock tree.** On BCM2712 the pixel/TMDS clock
is generated by the HDMI PHY PLL itself (section 9), from the 54 MHz on-chip
oscillator. This is the single most important structural difference from
BCM2708/2711 and it means a mode set does *not* require a firmware clock call
for the pixel rate.

Two firmware clocks must still be raised, via the mailbox `SET_CLOCK_RATE`
(tag `0x00038002`) / `GET_CLOCK_RATE` tags, which AROS already has:

| Purpose | Firmware clock ID | Required rate |
|---|---|---|
| HSM (HDMI state machine) | 13 (`M2MC`) | `max(120 MHz, tmds_char_rate * 1.01)` |
| Pixel BVB | 14 (`PIXEL_BVB`) | 75 MHz if TMDS ≤ 148.5 MHz; 150 MHz if ≤ 297 MHz; 300 MHz above |

Both are *minimum* rates. Setting them lower than the pixel rate produces a
FIFO underflow; the HSM rule ("infinitesimally faster than pixel clock") comes
from the VideoCore firmware itself, and a 1 % margin is the value in field use.
The 120 MHz floor matters only for very low pixel clocks.

Lower both to 0 (or simply leave them) on teardown.

**DVP block** at `+0x700000`:

* `+0x04` SW_INIT — reset bits. Bit 1 = HDMI0, bit 2 = HDMI1. Active high:
  set the bit, wait ≥1 µs, clear it, to pulse-reset that HDMI controller.
  (Bit 0 and bits 3..5 exist but are not needed for HDMI.)
* `+0x08` MISC_CONFIG — clock gates, **set-to-disable**. Bit 3 gates the
  HDMI0 108 MHz clock, bit 4 gates HDMI1. Clear the bit to enable the clock.
  This is the "audio" clock in Linux terms but it also feeds CEC timing.


## 4. Data flow

```
memory ──▶ HVS (compositor, display lists, scaling, blending)
             │ channel 0/1/2, COB output FIFO
             ▼
          Pixelvalve 0/1 (timing generator: h/v counts, sync polarity, FIFO)
             │
             ▼
          HDMI controller ("hdmi" + "hd" + "dvp" + "csc" blocks)
             │  frame scheduler, packet RAM, CSC, deep-colour/GCP
             ▼
          HDMI PHY (PLL + 3 data lanes + clock lane) ──▶ TMDS
```

Fixed wiring on BCM2712: HVS channel 0 → pixelvalve 0 → HDMI0;
HVS channel 1 → pixelvalve 1 → HDMI1. Channel 2 exists and feeds the writeback
path. Pixelvalve `CLK_SELECT` is 0 for HDMI on this SoC (on 2708 it was 1).


## 5. HVS (SCALER6 / SCALER6D)

### 5.1 Global registers

Same offsets on C0 and D0:

| Offset | Register |
|---|---|
| `+0x000` | VERSION (bits 7:0 = 0x53 / 0x54) |
| `+0x004` | CXM_SIZE — **display-list RAM size in words** |
| `+0x008` | LBM_SIZE — line-buffer memory size |
| `+0x00c` | UBM_SIZE — unified/prefetch buffer memory size |
| `+0x010` | COBA_SIZE |
| `+0x014` | COB_SIZE |
| `+0x020` | CONTROL |
| `+0x024` | FETCHER_STATUS |
| `+0x028` | FETCH_STATUS |
| `+0x02c` | HANDLE_ERROR |
| `+0x0fc` | HVS_ID (`0x64647276`) |

`CONTROL` bits: 31 = HVS_EN, 22:18 = PF_LINES (prefetch depth), 16 =
ABORT_ON_EMPTY, 13:12 = DSP1_TARGET, 7:4 = MAX_REQS. Firmware leaves this
enabled; a takeover can leave it alone. If you re-init it from scratch, the
working configuration is HVS_EN | PF_LINES=8 | MAX_REQS=15.

Arbiter priority registers (PRI_MAP0/PRI_MAP1) should be set to all-ones for
maximum HVS priority; on C0 they are at `+0x0b8`/`+0x0bc`, on D0 at
`+0x038`/`+0x03c`.

Display list RAM begins at HVS `+0x4000`. `CXM_SIZE` gives its length in words;
on the Pi 500+ the firmware's four lists occupy `+0x4000..+0x5000`. Reserve the
first 32 words for the bootloader and allocate above that.

### 5.2 Per-channel registers

The bank differs by revision. Three channels, `ch` = 0..2.

**D0** (base `0x100 + 0x40*ch`):

| Rel | Register |
|---|---|
| `+0x00` | CTRL0 |
| `+0x04` | CTRL1 |
| `+0x08` | BGND0 |
| `+0x0c` | BGND1 |
| `+0x10` | **LPTRS** — display-list head (writable) |
| `+0x14` | COB |
| `+0x18` | STATUS |
| `+0x1c` | **DL** — active list pointer (read-only) |
| `+0x20` | RUN |
| `+0x24` | QOS |
| `+0x28` | PROF |

**C0**: CTRL0 at `0x030 + 0x20*ch`, then CTRL1 `+0x04`, BGND `+0x08`,
LPTRS `+0x0c`, COB `+0x10`, STATUS `+0x14`, DL `+0x18`, RUN `+0x1c`.

Field layouts (identical on both):

* **CTRL0**: bit31 ENB, bit30 RESET, bits28:16 FWIDTH = *hdisplay − 1*,
  bit15 ONESHOT, bits14:13 ONECTX, bits12:0 LINES = *vdisplay − 1*.
  This is the register AROS already found reading `0x877f0437` for 1920×1080.
* **CTRL1**: bit8 BGENB (background fill enable), bit0 INTLACE.
* **LPTRS**: bits11:0 HEADE = display-list head as a **word offset from the
  dlist RAM base** (`+0x4000`), i.e. the value AROS read as `0x2a0` → `+0x4a80`.
* **DL**: bits11:0 LACT = the list the HVS is currently executing. Read-only
  status. Writing LPTRS and watching DL follow is the correct way to confirm a
  repoint took; it latches at frame start.
* **STATUS**: bit22 EMPTY, bits21:16 FRCNT (frame counter), bit15 OFIELD,
  bits14:13 MODE (0 disabled, 1 init, 2 run, 3 EOF), bits12:0 YLINE.
* **COB**: bits31:16 TOP, bits15:0 BASE — the channel's slice of the composite
  output buffer, in pixels.

### 5.3 Display list entry format

A display list is a sequence of entries in dlist RAM, terminated by a word with
bit 31 set. Entries are word-aligned and variable length; **CTL0 bits 29:24
(NEXT) give the word offset from the start of this entry to the start of the
next one**, so the writer chooses the stride. The firmware uses 32, leaving the
tail filled with `0xb0b0b0b0`; there is no requirement to match that.

Word order for a plane entry:

```
[0] CTL0
[1] POS0
[2] CTL2
[3] POS1      <- present only when the plane is scaled (CTL0 UNITY clear)
[4] POS2
[5] context   <- HVS-written; write 0xc0c0c0c0 when authoring
[6] PTR0      }
[7] PTR1      } repeated per source plane (1 for RGB, 2-3 for planar YUV)
[8] PTR2      }
    ...
    LBM base          <- only if vertical scaling is in use
    scaling params    <- only if any scaling is in use
    4 x filter phase  <- only if PPF (polyphase) scaling is in use
```

and the list ends with a word of `0x80000000` (END).

**CTL0**

| Bits | Meaning |
|---|---|
| 31 | END — this word terminates the list |
| 30 | VALID |
| 29:24 | NEXT — word offset to the next entry |
| 23 | RGB_TRANS — transparent-colour keying (unused) |
| 22:20 | ADDR_MODE — 0 linear, 1 128B tiled, 2 256B tiled, 3 MAP8, 4 UIF |
| 19:18 | ALPHA_MASK — **0 = honour per-pixel alpha; 3 = fixed alpha (D0 only)** |
| 15 | UNITY — set when source and destination sizes are equal (no POS1) |
| 14:13 | ORDERRGBA — channel order. Set = RGBA byte order, clear = ARGB |
| 10:8 | SCL1_MODE — scaling mode for source plane 1 |
| 7:5 | SCL0_MODE — scaling mode for source plane 0 |
| 4:0 | PIXEL_FORMAT — 7 = RGBA8888 |

Sanity check against the firmware's own 1080p entry, `0x600ce007`:
VALID set, NEXT = 32, ADDR_MODE = 0 (linear), ALPHA_MASK = 3 (fixed),
UNITY set, ORDERRGBA = 2, format 7. Consistent with everything observed.

**POS0** — bits28:16 START_Y, bit15 HFLIP, bits12:0 START_X.
(AROS's `y<<16 | x` reading is correct; the fields are simply 13 bits wide.)

**CTL2**

| Bits | Meaning |
|---|---|
| 31:30 | ALPHA_MODE — 0 pipeline (per-pixel), 1 fixed, 2 fixed-nonzero, 3 fixed-over-0x07 |
| 29 | ALPHA_PREMULT |
| 28 | ALPHA_MIX — blend the fixed alpha with the per-pixel alpha |
| 26 | BFG — background fill |
| 25 (C0) | CSC_ENABLE |
| 18:16 (C0) | CFC control: colour encoding + 3 × range |
| 19 (D0) | CSC_ENABLE |
| 22:20 (D0) | CFC control |
| 15:4 | ALPHA — 12-bit fixed alpha value |

The firmware's `0x0000fff0` is therefore ALPHA_MODE = pipeline with a fixed
alpha of 0xfff — and per-pixel alpha is suppressed by CTL0 ALPHA_MASK = 3, not
by CTL2. **For the hardware cursor: keep CTL2 as the firmware has it but clear
CTL0 bits 19:18.** On C0, instead set CTL2 ALPHA_MODE = 0 and leave CTL0
ALPHA_MASK = 0; C0 has no CTL0 fixed-alpha encoding.

**POS1** (scaled entries only) — bits28:16 SCL_LINES = *destination height − 1*,
bits12:0 SCL_WIDTH = *destination width − 1*.

**POS2** — bits28:16 SRC_LINES = *source height − 1*, bits12:0 SRC_WIDTH =
*source width − 1*. For YUV444 sources the hardware wants the width doubled.

**PTR0**

| Bits | Meaning |
|---|---|
| 31 | VFLIP |
| 28:16 | UPM_BASE — prefetch buffer base, in units of 256 bytes |
| 14:10 | UPM_HANDLE — prefetch-buffer handle, 0-based |
| 9:8 | UPM_BUFF_SIZE — 0 = 2 lines, 1 = 4, 2 = 8, 3 = 16 |
| 7:0 | UPPER_ADDR — bits 39:32 of the source address |

This is the word AROS had been treating as an opaque "scratch pointer", and it
explains both prior observations exactly: the full-width firmware plane reads 0
because its UPM allocation happens to start at base 0 with handle 0, while the
640-wide HDMI1 plane reads `0x01992000` = UPM_BASE 0x199, handle 8, 2 lines.
It also explains why 40 planes sharing one value each drew a single scanline:
they were sharing one prefetch buffer and one handle, not one memory region.

**PTR1** — bits 31:0 of the source address. Together with PTR0 UPPER_ADDR this
gives 40-bit reach, so framebuffers above 4 GB are addressable and the
`MEMF_31BIT` constraint in the current driver can be dropped.

**PTR2** — bits16:0 PITCH, in bytes. (For SAND-tiled sources this word instead
carries a fetch count in bits 26:16; irrelevant for a 2D driver.)

### 5.4 UPM — the prefetch buffer allocator

Every plane needs its own slice of the on-chip unified buffer memory, plus its
own handle. Getting this wrong is what produced the single-scanline overlay.

* Arena size: read `UBM_SIZE` at `+0x00c`. A conservative fallback is
  1024 × 256 bytes = 256 KB.
* Allocation granularity: **256 bytes**. `UPM_BASE` is the byte offset divided
  by 256.
* Handles: 1..32 available; the entry field holds *handle − 1*, so at most 32
  planes can be live across all channels.
* Required size for a linear plane, with a chosen buffer depth of *L* lines
  (*L* = 2 for `UPM_BUFF_SIZE` = 0):

  ```
  words_per_line   = (pitch_bytes + 62) / 32
  fetch_region     = words_per_line * 32
  size             = round_up(fetch_region * L, 256)
  ```

  The `+62` (rather than `+31`) is deliberate: it reserves an extra word so an
  unaligned start does not overrun the region.

Two lines of depth is enough for unscaled scanout. Deeper buffers only matter
under memory-bandwidth pressure.

### 5.5 LBM — line buffer memory

Only needed when a plane scales vertically, or when the source is YUV. The
entry gets one extra word after the pointer words holding the LBM base. The
arena is separate from UPM; read `LBM_SIZE` for its extent. A 2D driver that
letterboxes rather than scales never touches this.

### 5.6 COB — composite output buffer

Each channel needs a slice, programmed once at init. The BCM2712 COB is sized
for a 3840-pixel line; a working partition is:

```
ch2: base 0,                 top 3840
ch1: base 3856,              top 3840 + 4*3840
ch0: base (prev top) + 16,   top (prev top) + 4*3840
```

i.e. channel 2 gets a single line (writeback), channels 1 and 0 get four lines
each, with a 16-pixel gap between slices. Check the total against `COB_SIZE`
before writing; if the firmware has already programmed a sane partition and you
are only taking over channel 0, leave it alone.

### 5.7 Scaling filter kernel

The polyphase filter kernel lives in dlist RAM and a scaled entry references it
by word offset in its filter-phase words (four identical words: HPPF/VPPF for
source planes 0 and 1). The firmware parks a Mitchell–Netravali kernel in the
unused tail of the END slot at `+0x4004..+0x402c`; AROS has already captured it
and confirmed it is the same 11-word palindromic kernel as on Pi 4. Reuse that
offset rather than uploading a kernel of your own.


## 6. Pixelvalve

Register map (offsets from the PV base, identical to BCM2711):

| Offset | Register |
|---|---|
| `+0x00` | CONTROL |
| `+0x04` | V_CONTROL |
| `+0x08` | VSYNCD_EVEN |
| `+0x0c` | HORZA |
| `+0x10` | HORZB |
| `+0x14` | VERTA |
| `+0x18` | VERTB |
| `+0x1c` | VERTA_EVEN |
| `+0x20` | VERTB_EVEN |
| `+0x24` | INTEN |
| `+0x28` | INTSTAT |
| `+0x2c` | STAT |
| `+0x30` | HACT_ACT |
| `+0x34` | MUX_CFG |
| `+0x94` | PIPE_INIT_CTRL (gen 6 only) |

**CONTROL**: bits26:25 FIFO_LEVEL_HIGH, bits23:21 FORMAT (0 = 24-bit RGB),
bits20:15 FIFO_LEVEL, bit14 CLR_AT_START, bit13 TRIGGER_UNDERFLOW,
bit12 WAIT_HSTART, bits5:4 PIXEL_REP (encoded as *rep − 1*),
bits3:2 CLK_SELECT (**0 for HDMI on BCM2712**), bit1 FIFO_CLR, bit0 EN.

**V_CONTROL**: bit29 ODD_TIMING, bits22:6 ODD_DELAY, bit5 ODD_FIRST,
bit4 INTERLACE, bit3 DSI, bit2 COMMAND, bit1 CONTINUOUS, bit0 VIDEN.

**HORZA**: bits31:16 HBP, bits15:0 HSYNC.
**HORZB**: bits31:16 HFP, bits15:0 HACTIVE.
**VERTA**: bits31:16 VBP, bits15:0 VSYNC.
**VERTB**: bits31:16 VFP, bits15:0 VACTIVE.

**INTEN / INTSTAT** bits: 9 VID_IDLE, 8 VFP_END, **7 VFP_START**, 6 VACT_START,
5 VBP_START, 4 VSYNC_START, 3 HFP_START, 2 HACT_START, 1 HBP_START,
0 HSYNC_START. Write-1-to-clear on INTSTAT.

### 6.1 Pixels per clock — the thing that trips people up

BCM2712 has a two-pixel-per-clock datapath, but the pixelvalve can be told to
present it either way, and the two choices need *different* horizontal counts:

* **1 pixel/clock + `V_CONTROL` bit 29 (ODD_TIMING) set** — horizontal fields
  carry the full, unhalved counts. This is what Linux uses for progressive
  modes and it is the one to implement: it needs no divisibility of the timing
  by 2 and so supports odd horizontal totals.
* **2 pixels/clock, ODD_TIMING clear** — every horizontal field is halved. This
  is what the boot firmware programs, and it is why the AROS dump read hact 960
  / htotal 1100 for a 1920×1080 mode. Required for interlaced modes.

Whichever you pick, the resulting pixel clock is the same 148.5 MHz. A dump of
the firmware's PV therefore does *not* directly give you the values to write if
you choose ODD_TIMING; double them first.

Interlaced modes must use 2 pixels/clock. Odd horizontal timings are not
supported in interlace on this SoC.

### 6.2 Programming a mode

With `ppc` = 1 or 2 per above and `rep` = pixel repetition (1 for HDMI):

```
HORZA  = ((htotal - hsync_end) * rep / ppc) << 16 | ((hsync_end - hsync_start) * rep / ppc)
HORZB  = ((hsync_start - hdisplay) * rep / ppc) << 16 | (hdisplay * rep / ppc)
VERTA  = (vtotal - vsync_end) << 16 | (vsync_end - vsync_start)
VERTB  = (vsync_start - vdisplay) << 16 | vdisplay
```

Vertical counts are never divided.

For interlace, additionally program VERTA_EVEN / VERTB_EVEN with the even
field's back/front porches, increment the odd field's VBP by one, set
V_CONTROL INTERLACE, and put `htotal * rep / (2 * ppc)` in the ODD_DELAY field.

Then:

```
MUX_CFG        = 8 << 2            (RGB pixel mux: no swap)
PIPE_INIT_CTRL = INIT_EN | INIT_WIDTH=1 | INIT_IDLE=1
                 (bits 11:8 width, 7:4 idle, plus the enable bit)
CONTROL        = FIFO_CLR | fifo-level bits | FORMAT=0 | PIXEL_REP=rep-1
                 | CLR_AT_START | TRIGGER_UNDERFLOW | WAIT_HSTART
                 | CLK_SELECT=0
```

FIFO depth on BCM2712 is 64 entries. The fill level to program is a function of
depth and format; start from the value the firmware left in CONTROL bits 20:15
for the boot mode and keep it — an incorrect level shows up as tearing or an
underflow storm, not as a dead screen.

**Reset sequence** — the PV must be disabled before its FIFO can be flushed:
clear CONTROL bit 0, then set CONTROL bit 1 (FIFO_CLR).


## 7. HDMI controller

Register offsets within the `hdmi` block (`+0x701400` / `+0x706400`):

| Offset | Register |
|---|---|
| `+0x07c` | FIFO_CTL |
| `+0x0a4` | MAI_CHANNEL_MAP |
| `+0x0a8` | MAI_CONFIG |
| `+0x0c0` | AUDIO_PACKET_CONFIG |
| `+0x0c4` | RAM_PACKET_CONFIG |
| `+0x0cc` | RAM_PACKET_STATUS |
| `+0x0d0` | CRP_CFG |
| `+0x0d4` | CTS_0 |
| `+0x0d8` | CTS_1 |
| `+0x0e8` | SCHEDULER_CONTROL |
| `+0x0ec` | HORZA |
| `+0x0f0` | HORZB |
| `+0x0f4` | VERTA0 |
| `+0x0f8` | VERTB0 |
| `+0x100` | VERTA1 |
| `+0x104` | VERTB1 |
| `+0x114` | MISC_CONTROL |
| `+0x18c` | DEEP_COLOR_CONFIG_1 |
| `+0x194` | GCP_CONFIG |
| `+0x198` | GCP_WORD_1 |
| `+0x1c8` | HOTPLUG |
| `+0x1e4` | SCRAMBLER_CTL |

`hd` block (`+0x720000`, shared between ports — note the offsets *differ* per
port inside it):

| Offset | Register |
|---|---|
| `+0x000` | DVP_CTL |
| `+0x010` / `+0x030` | MAI_CTL (HDMI0 / HDMI1) |
| `+0x014` / `+0x034` | MAI_THR |
| `+0x018` / `+0x038` | MAI_FMT |
| `+0x01c` / `+0x03c` | MAI_DATA |
| `+0x020` / `+0x040` | MAI_SMP |
| `+0x044` | VID_CTL |
| `+0x060` | FRAME_COUNT |

`dvp` block (`+0x701000` / `+0x706000`): `+0x0bc` CLOCK_STOP,
`+0x0f0` VEC_INTERFACE_CFG, `+0x0f4` VEC_INTERFACE_XBAR.

`rm` block: `+0x000` RM_CONTROL, `+0x018` RM_OFFSET, `+0x01c` RM_FORMAT.

`csc` block: `+0x000` CSC_CTL, `+0x004`..`+0x018` the six coefficient-pair
registers (12_11, 14_13, 22_21, 24_23, 32_31, 34_33), `+0x02c`
CSC_CHANNEL_CTL.

### 7.1 Timings

Unlike the pixelvalve, the HDMI controller always takes **unhalved** horizontal
counts, multiplied by pixel repetition:

```
HORZA  = (vsync_positive ? bit15 : 0) | (hsync_positive ? bit14 : 0)
       | ((hsync_start - hdisplay) * rep) << 16     [bits 28:16, HFP]
       | (hdisplay * rep)                           [bits 13:0,  HAP]

HORZB  = ((htotal - hsync_end) * rep) << 16         [bits 26:16, HBP]
       | ((hsync_end - hsync_start) * rep)          [bits 10:0,  HSP]

VERTA  = (vsync_end - vsync_start) << 24            [bits 28:24, VSP]
       | (vsync_start - vdisplay) << 16             [bits 22:16, VFP]
       | vdisplay                                   [bits 12:0,  VAL]

VERTB  = vspo << 16                                 [bits 29:16]
       | (vtotal - vsync_end)                       [bits 8:0,   VBP]
```

VERTA is written to both VERTA0 and VERTA1. VERTB1 gets
`vspo = htotal >> (2 - rep)` and, for interlace, VBP incremented by one;
VERTB0 (the even field) gets `vspo = 0` and the uncorrected VBP.

Also program:

* `MISC_CONTROL` bits 3:0 = *rep − 1*.
* `DEEP_COLOR_CONFIG_1`: bits 10:8 INIT_PACK_PHASE = 2, bits 3:0 COLOR_DEPTH =
  0 for 8 bpc (5 for 10 bpc, 6 for 12 bpc).
* `GCP_WORD_1`: bits 15:8 = the same depth code, bits 7:0 = general-control
  subpacket byte 0 — set bit 4 (clear-AVMUTE).
* `GCP_CONFIG` bit 31 = GCP_ENABLE.
* `CLOCK_STOP` (in the `dvp` block) = 0 to release the pixel clock.

### 7.2 Colour

For an RGB output path: write `VEC_INTERFACE_CFG` = 0, `VEC_INTERFACE_XBAR` =
`0x354021` (the RGB channel crossbar), `CSC_CHANNEL_CTL` = 0, and `CSC_CTL` =
enable | mode=custom, with an identity matrix in the coefficient registers
(full range) or a 16..235 compression matrix (limited range).

The coefficient encoding is signed fixed point packed two-per-register. Rather
than transcribing a matrix, read back the six coefficient registers that the
firmware left after boot — it configures a full-range RGB path, which is what a
desktop wants, and the values are then known-good for this silicon. Record them
and re-apply on every mode set.

### 7.3 Scrambling (TMDS > 340 MHz)

Required above 340 MHz TMDS character rate — i.e. anything past 1080p60 /
1440p60 / 2160p30. Two halves, and both are needed:

1. Over DDC, using the SCDC address (slave 0x54): set the high-TMDS-clock-ratio
   bit and the scrambling-enable bit in the TMDS Config register, then poll the
   Scrambler Status register to confirm the sink locked. This must be re-polled
   periodically (a few seconds) because sinks can drop out of scrambled mode.
2. In the transmitter: set `SCRAMBLER_CTL` bit 0.

The PHY must also be told: see `TMDS_CLK_WORD_SEL` in section 9.

Until AROS has a DDC/SCDC implementation, **cap the mode list at 340 MHz**.
1920×1080@60 (148.5), 2560×1440@60 (241.5) and 3840×2160@30 (297) all fit
below the wall; 4K60 does not.

### 7.4 Hotplug

`HOTPLUG` bit 0 = connected. Polling it is adequate. For interrupt-driven
detection you need the AON L2 controller (`+0x1510600`, GIC SPI 239) and its
inputs 7/8 for HDMI0, 14/15 for HDMI1.


## 8. EDID over DDC

The DDC controllers are **Broadcom STB I²C** blocks at `+0x1508200` and
`+0x1508280`, not the Designware controller AROS already has for the 2712.
They are behind their own L2 interrupt controller at `+0x1508380` (GIC SPI 242,
inputs 1 and 2), but polled operation avoids needing that.

The firmware's `GET_EDID_BLOCK` mailbox tag **does not work on BCM2712** —
AROS measured error `0x80000001`. (It does work on BCM2711 and older.)

Register layout, 0x58 bytes. Verified on a Pi 500+ with `raspi-ddcprobe`, both
against the state the firmware leaves after its own EDID read and by an EDID
read that matched the same sink's mailbox EDID on a Pi 4 byte for byte:

| Offset | Register | Notes |
|---|---|---|
| `+0x00` | CHIP_ADDRESS | 8-bit address incl. R/W bit (`0xa0`/`0xa1` for EDID) |
| `+0x04`..`+0x20` | DATA_IN0..7 | bytes **sent** to the slave |
| `+0x24` | CNT | bits 5:0 = transfer length in bytes |
| `+0x28` | CTL | 1:0 DTF (0 = write, 1 = read), 5:4 SCL_SEL, 6 INT_EN, 7 DIV_CLK |
| `+0x2c` | IIC_ENABLE | 0 ENABLE, 1 INTRP (transfer done), 2 NOACK |
| `+0x30`..`+0x4c` | DATA_OUT0..7 | bytes **read** from the slave |
| `+0x50` | CTLHI | bit 6 = 32-bit data registers (4 bytes each, little-endian) |
| `+0x54` | SCL_PARAM | not needed |

* The firmware leaves CTL = `0x90` (SCL_SEL 1 + DIV_CLK = 97.5 kHz) and
  CTLHI = `0x50`. Bit 4 of CTLHI is unidentified; leave it as found.
* With 32-bit data registers a transfer moves up to 32 bytes; the firmware
  reads EDID in 32-byte chunks too.
* Polled transaction: IIC_ENABLE = 0, set CHIP_ADDRESS, CNT, CTL (INT_EN
  clear), fill DATA_IN for a write, IIC_ENABLE = ENABLE, poll for INTRP, check
  NOACK, IIC_ENABLE = 0, then collect DATA_OUT for a read.
* An offset write followed by a separate read (each with its own STOP) works
  for EDID blocks 0 and 1. Blocks 2+ need the E-DDC segment pointer (slave
  0x30) with a repeated START; the NOSTOP/NOSTART/RESTART bits in IIC_ENABLE
  that would do that are not verified.
* The firmware also talks to SCDC (slave 0x54) on both ports after boot —
  its last transaction left CHIP_ADDRESS = `0xa8`. The controller is shared
  with the firmware; restore CTL/CTLHI/CHIP_ADDRESS after use.

`vcgfx_edid.c` implements this for the driver.


## 9. HDMI PHY

Register offsets within the `phy` block (`+0x701d00` / `+0x706d00`):

| Offset | Register |
|---|---|
| `+0x000` | TX_PHY_RESET_CTL |
| `+0x004` | TX_PHY_POWERUP_CTL |
| `+0x008` | TX_PHY_CTL_0 (data lane 0) |
| `+0x00c` | TX_PHY_CTL_1 (data lane 1) |
| `+0x010` | TX_PHY_CTL_2 (data lane 2) |
| `+0x014` | TX_PHY_CTL_CK (clock lane) |
| `+0x01c` | TX_PHY_PLL_REFCLK |
| `+0x028` | TX_PHY_PLL_POST_KDIV |
| `+0x02c` | TX_PHY_PLL_VCOCLK_DIV |
| `+0x044` | TX_PHY_PLL_CFG |
| `+0x054` | TX_PHY_TMDS_CLK_WORD_SEL |
| `+0x060`..`+0x080` | TX_PHY_PLL_MISC_0 .. MISC_8 |
| `+0x190` | TX_PHY_PLL_RESET_CTL |
| `+0x194` | TX_PHY_PLL_POWERUP_CTL |

### 9.1 PLL arithmetic

Reference oscillator: **54 MHz**. VCO must land in 8–12 GHz.

```
find the smallest div with tmds_rate * div * 10 >= 8e9      -> min_div
find the largest  div with tmds_rate * div * 10 <  12e9     -> max_div
vco_div  = min_div + (max_div - min_div) / 2                (midpoint)
vco_freq = tmds_rate * vco_div * 10
```

The rate-manager offset is a 9.22 fixed-point ratio of VCO to reference:

```
rm_offset = ((vco_freq * 2) << 22) / 54_000_000 >> 2        (64-bit intermediate)
```

written to `RM_OFFSET` with bit 31 (OFFSET_ONLY) set and the value in bits 30:0.

Worked example, 1080p60: TMDS = 148.5 MHz. `148.5e6 * 6 * 10` = 8.91 GHz, in
range; min_div = 6, max_div = 8, so vco_div = 7 and vco_freq = 10.395 GHz.

### 9.2 Register fields

**PLL_REFCLK**: bit13 REFCLK_SEL_CMOS, bits9:0 REFFRQ = 54 (the reference in MHz).

**PLL_POST_KDIV**: bit4 BYPASS_EN, bits3:2 CLK0_SEL, bits1:0 KDIV.
Reset state is BYPASS_EN alone; the working configuration is CLK0_SEL = 2,
KDIV = 1, bypass clear.

**PLL_VCOCLK_DIV**: bit10 VCODIV_EN, bits9:0 VCODIV = the `vco_div` computed above.

**PLL_CFG**: PDIV field = 0.

**TMDS_CLK_WORD_SEL**: 3 when TMDS ≥ 340 MHz, otherwise 0.

**POWERUP_CTL**: bit8 BG, bit7 LDO, bit6 BIAS, bit4 RNDGEN, bit3 TX_CK,
bit2 TX_2, bit1 TX_1, bit0 TX_0. Enable all except RNDGEN for video.

**PLL_POWERUP_CTL**: bit0 PLL_PWRUP.

**PLL_RESET_CTL**: bit1 PLLPOST_RESETB, bit0 PLL_RESETB. Both are *de*-assert
bits: clear PLL_RESETB then set it to pulse the PLL out of reset.

**RESET_CTL**: written as `0x7f` to release all lanes (7 reset domains).

**CTL_0/1/2/CK** — per-lane analog drive, identical layout on all four:

| Bits | Field |
|---|---|
| 31:28 | EXT_CURRENT_CTL |
| 27 | FFE_ENABLE |
| 26 | SLEW_RATE_CTL |
| 25 | FFE_POST_TAP_EN |
| 24:23 | LDMOS_BIAS_CTL |
| 22 | COM_MODE_LDMOS_EN |
| 21 | EDGE_SEL |
| 20 | EXT_CURRENT_SRC_HS_EN |
| 19:18 | TERM_CTL |
| 17 | EXT_CURRENT_SRC_EN |
| 16 | INT_CURRENT_SRC_EN |
| 15:12 | INT_CURRENT_CTL |
| 11 | INT_CURRENT_SRC_HS_EN |
| 10:8 | MAIN_TAP_CURRENT_SELECT |
| 7:5 | POST_TAP_CURRENT_SELECT |
| 4:3 | SLEW_CTL_SLOW_LOADING |
| 2:1 | SLEW_CTL_SLOW_DRIVING |
| 0 | FFE_PRE_TAP_EN |

Lane mapping on BCM2712 is straight-through: PHY lanes 0/1/2/CK correspond to
TMDS channels 0/1/2/clock, for both HDMI ports.

### 9.3 Values this document deliberately does not give

Two sets of numbers are analog tuning constants with no derivable formula:

1. **`PLL_MISC_0` .. `PLL_MISC_8`** — nine 32-bit words written unconditionally
   on every PHY init, independent of the mode. Because they are mode-independent
   and the firmware programs the PHY at boot, **read all nine back from the live
   PHY block on your own board and hard-code what you read**. One dump gives you
   the complete set, and it is self-evidently correct for that silicon.

2. **Per-lane analog settings** in CTL_0/1/2/CK. These are banded by TMDS rate.
   The band boundaries are at approximately **222 MHz** and **297 MHz**: below
   222 MHz, between 222 and 297, and above 297 up to ~597 MHz. What varies
   across the bands is drive current (external and internal current control),
   whether the internal current source is enabled at all, termination (off /
   100 Ω / 50 Ω), slew-rate control, and half-swing enables on the clock lane —
   with the clock lane differing from the data lanes in the upper two bands.

   For the low band (which covers everything up to and including 1080p60 at
   148.5 MHz), **dump the four CTL registers after firmware boot and use those
   values**. That single dump unblocks the entire 1080p milestone.

   For the two higher bands you need either a monitor that forces the board into
   such a mode at boot — so the firmware programs the PHY for you and you can
   dump it — or the Broadcom documentation. Do not extrapolate; getting drive
   current or termination wrong at 297 MHz produces sparkle and eye-closure that
   looks like a memory-bandwidth problem and will cost days.

### 9.4 PHY init order

```
1.  RESET_CTL     = 0
2.  POWERUP_CTL   = 0
3.  PLL_POST_KDIV = BYPASS_EN                       (reset the PLL path)
4.  PLL_MISC_0..8 = the nine captured constants
5.  PLL_REFCLK    = REFCLK_SEL_CMOS | REFFRQ(54)
6.  RESET_CTL     = 0x7f
7.  RM_OFFSET     = OFFSET_ONLY | rm_offset          (in the rm block)
8.  PLL_VCOCLK_DIV = VCODIV_EN | vco_div
9.  PLL_CFG       = PDIV(0)
10. PLL_POST_KDIV = CLK0_SEL(2) | KDIV(1)
11. CTL_0, CTL_1, CTL_2, CTL_CK = per-lane settings for this rate band
12. TMDS_CLK_WORD_SEL = (tmds >= 340 MHz) ? 3 : 0
13. POWERUP_CTL   = BG|LDO|BIAS|TX_CK|TX_2|TX_1|TX_0
14. PLL_POWERUP_CTL = PLL_PWRUP
15. PLL_RESET_CTL &= ~PLL_RESETB
16. PLL_RESET_CTL |=  PLL_RESETB
```

Steps 1–3 are also the complete PHY *disable* sequence.


## 10. Full mode-set sequence

This ordering is not stylistic — each step depends on state established by the
previous one.

**Bring-up (per output)**

```
 1. Ensure HVS CONTROL has HVS_EN set; program COB slices once (5.6).
 2. Enable the DVP clock gate for this port (clear MISC_CONFIG bit 3 or 4).
 3. Pulse the DVP reset for this port (SW_INIT bit 1 or 2).
 4. Write hd DVP_CTL = 0; set CLOCK_STOP PIXEL (dvp +0x0bc bit 1).
 5. HVS channel: write CTRL0 = RESET; clear/set INTLACE in CTRL1;
    write CTRL0 = ENB | FWIDTH(hdisplay-1) | LINES(vdisplay-1).
 6. Build the display list in dlist RAM, then point LPTRS at it.
 7. Raise the HSM firmware clock to max(120 MHz, tmds * 1.01).
 8. Raise the pixel-BVB firmware clock to 75 / 150 / 300 MHz.
 9. Run the PHY init sequence of 9.4.
10. SCHEDULER_CONTROL |= MANUAL_FORMAT (bit15) | IGNORE_VSYNC_PREDICTS (bit5).
11. Write the HDMI timing registers (7.1) and CLOCK_STOP = 0.
12. Write the CSC configuration (7.2).
13. FIFO_CTL = MASTER_SLAVE_N (bit0).
14. Reset the pixelvalve (disable, then FIFO_CLR) and write its timings (6.2).
15. PV CONTROL |= EN.
16. PV V_CONTROL |= VIDEN.
17. hd VID_CTL = ENABLE | CLRRGB | UNDERFLOW_ENABLE | FRAME_COUNTER_RESET
                 | BLANK_INSERT_EN | (vsync_negative ? VSYNC_LOW : 0)
                 | (hsync_negative ? HSYNC_LOW : 0)
    then clear BLANKPIX (bit 18) in a second write.
18. SCHEDULER_CONTROL |= MODE_HDMI (bit0); poll HDMI_ACTIVE (bit1), up to 1 s.
19. RAM_PACKET_CONFIG = RAM_PACKET_ENABLE (bit16); write the AVI/audio/vendor
    infoframes into the packet RAM.
20. Recentre the transmitter FIFO (10.1).
21. If TMDS > 340 MHz, enable scrambling (7.3).
```

For a DVI sink (no HDMI vendor block in EDID), invert step 18: clear
RAM_PACKET_ENABLE, clear MODE_HDMI, and poll for HDMI_ACTIVE to go *low*.

**VID_CTL bits**: 31 ENABLE, 30 UNDERFLOW_ENABLE, 29 FRAME_COUNTER_RESET,
28 VSYNC_LOW, 27 HSYNC_LOW, 24 CLRSYNC, 23 CLRRGB, 18 BLANKPIX,
16 BLANK_INSERT_EN.

### 10.1 FIFO recentre

The transmitter FIFO must be recentred after video starts, twice, with a
1 ms gap:

```
drift = FIFO_CTL & 0xefff
FIFO_CTL = drift & ~RECENTER;  FIFO_CTL = drift | RECENTER
sleep 1 ms
FIFO_CTL = drift & ~RECENTER;  FIFO_CTL = drift | RECENTER
poll FIFO_CTL bit 14 (RECENTER_DONE)
```

RECENTER is bit 6. The `& 0xefff` mask drops the read-only status bits before
writing back.

### 10.2 Teardown

```
1. Clear PV V_CONTROL VIDEN; poll until it reads back clear.
2. **Wait 20 ms.** Non-negotiable: without it a pixel gets stuck in the
   unflushable FIFO between the pixelvalve and the HDMI controller, and every
   subsequent line is shifted right by one — the last pixel of a line appears
   as the first pixel of the next. It reproduces within about ten mode changes.
3. Disable scrambling if it was on; clear RAM_PACKET_ENABLE; clear
   SCHEDULER_CONTROL MODE_HDMI.
4. hd VID_CTL: clear ENABLE, set BLANKPIX.
5. Reset the pixelvalve (disable, FIFO_CLR).
6. HVS channel: CTRL0 |= RESET, then CTRL0 &= ~ENB. Poll STATUS MODE
   until it reads 0 (disabled).
7. PHY disable (steps 1-3 of 9.4).
8. Drop the HSM and BVB firmware clocks.
```

Allow another ~20 ms after step 6 before re-enabling anything.


## 11. Vblank and page flipping

Use **pixelvalve interrupts**, not HVS EOF. PV0 and PV1 each own a direct GIC
SPI (101 and 110 → AROS IRQ 133 and 142), so no L2 demux driver is needed.
The HVS EOF interrupts sit behind the disp L2 controller at `+0x502000` and are
not worth the extra driver for a 2D path.

* Enable: `INTEN = VFP_START` (bit 7).
* In the handler: read INTSTAT, and if VFP_START is set, write it back to
  clear, then signal the waiter.
* Disable: `INTEN = 0`, then write INTSTAT to clear any pending bit.

VFP_START (start of vertical front porch) is the right edge for a flip: it is
the last moment before the frame ends, so a display-list repoint issued from
the handler is picked up by the HVS for the next frame.

**Display-list repoints latch at frame start on BCM2712.** This is confirmed on
hardware and it is the big divergence from Pi 3 and Pi 4, where a repoint took
effect mid-scanout and forced in-place patching of a live list. On Pi 5 you can
build a complete list in a spare region and simply write LPTRS; double-buffer
two list regions and alternate. Watch DL (the active pointer) follow LPTRS to
confirm.

Note the entry context word (`[5]`, written `0xc0c0c0c0`) is HVS-written status
and reads back as `0x80000000 | current_scanline`; a value of `0x00008000` is a
"beam is inside this plane's rows" snapshot, not a rejection marker.


## 12. Framebuffer allocation

The firmware's framebuffer allocator is effectively gone on BCM2712:

* `ALLOCMEM` returns error `0x80000001` — there is no VC allocator.
* `FBFREE` followed by `FBALLOC` is acknowledged but answers base 0, size 0,
  and `GETPITCH` then returns 0. The firmware releases the boot framebuffer and
  cannot make another.
* `GETVRES` == `GETRES`, `TESTVRES` refuses double height, `TESTRES` echoes the
  current mode for every request, `SETVOFFSET` is acked but `GETVOFFSET` stays 0.

Consequences for the driver:

* Never issue `FBFREE` or `FBALLOC`. Adopt the bootstrap's surface via
  `KATTR_FrameBuffer` / `FrameBufferPitch` / `Width` / `Height`.
* Never trust `TESTRES` to validate a mode — it says yes to everything.
* All buffers the driver scans out are ordinary AROS allocations. With PTR0
  UPPER_ADDR they may live anywhere in the 40-bit space, so `MEMF_31BIT` is not
  required (the current `vcgfx_hvs6.c` restriction can be removed once PTR0/PTR1
  are split correctly).
* Scanout buffers want **write-combining**, i.e. Normal-NC. On this port
  `MAP_CacheInhibit` means Device-nGnRnE, which is wrong for a framebuffer —
  use `MAP_WriteThrough`. Clean the cache before the remap and over-allocate so
  the page-rounded range stays inside the driver's own block.
* RAM is identity-mapped (`CachePreDMA` returns the virtual address), so a plain
  `CacheClearE(CACRF_ClearD)` is enough to make CPU writes visible to the HVS.


## 13. Suggested implementation order

Each phase ends in something observable on a real panel.

1. **Read-back and record.** Extend `hvsdump` to capture, at the boot mode:
   the nine `PLL_MISC` words, the four PHY lane CTL words, the six CSC
   coefficient registers, `SCALER6_VERSION`, `CXM_SIZE`, `UBM_SIZE`,
   `LBM_SIZE`, `COB_SIZE`, and the PV `CONTROL` FIFO level. These become
   compile-time constants. Nothing else can start without them.
   **Done 2026-09-27 with `raspi-dispdump`, see section 15.**

2. **Correct the existing dlist decoding.** Split `[5]`/`[6]` into PTR0/PTR1,
   implement the UPM allocator (5.4), clear CTL0 bits 19:18 on the cursor plane.
   This alone should fix the opaque-box cursor and the overlay, with no
   modesetting at all — and it is independently valuable.
   **Done in `vcgfx_hvs6.c`.**

3. **Own the pixelvalve at the existing mode.** Take over PV0: disable, program
   the same timings the firmware used (converted to 1 ppc + ODD_TIMING per 6.1),
   re-enable. Success = an unchanged, stable picture. This proves the timing
   arithmetic without involving the PHY.
   **Done 2026-09-27 with `raspi-pvtest`** — both the firmware's own 2 ppc
   values and 1 ppc + ODD_TIMING with doubled horizontal counts (HORZA
   `0094002c`, HORZB `00580780`) give a picture at 60 frames/s. The sink
   drops sync for 1-2 s while VIDEN is off; that is expected.

4. **Own the PHY at the existing mode.** Run 9.4 with a `vco_div` computed for
   148.5 MHz and the captured lane settings. Success = unchanged picture, and
   `GETCLKMEASURED` for the pixel clock still reads 148,500,000.
   **Done 2026-09-27 with `raspi-phytest`** — the 9.1 arithmetic and the
   section 15 constants reproduce the live PHY exactly; after the full 9.4
   sequence the picture returns at 60 frames/s, pixel clock 148.506 MHz.

5. **First real mode set.** 1280×720@60 (74.25 MHz) — same PHY rate band, half
   the pixel clock, and a mode every panel accepts. Full sequence of section 10.
   **Done 2026-09-27 with `raspi-modetest`** — 1080p60 → 720p60 → 1080p60 on
   a Pi 500+; pixel clock measured 74,250,000 Hz, 60 frames/s, the sink showed
   720p full screen. Firmware clocks, CSC and infoframes left as found.

6. **Mode list and mode switching.** Standard CEA/VESA timings up to 340 MHz
   TMDS, with clean teardown (10.2) between modes. Exercise the 20 ms wait by
   switching modes in a loop at least 20 times and checking for the
   one-pixel-shift artefact.
   **Done 2026-09-27 with `raspi-modetest`** — 20 round trips 720p ↔ 1080p,
   40 of 40 switches at 60 frames/s with the pixel clock on target and no
   line shift; 640×480 (25.175 MHz, negative sync), 1440×900 (106.5 MHz)
   and 1680×1050 (146.25 MHz) each set and shown correctly.

7. **Vblank interrupts and paced flipping** (section 11).
   **Interrupt confirmed 2026-09-28:** measured against the HVS frame counter,
   PV0 INTEN bit 7 (VFP_START) gives 4 interrupts in 4 frames on IRQ 133
   (GIC SPI 101), as section 11 says. vcgfx sleeps flips and overlay latches
   on it.

8. **DDC/EDID** (section 8) — a Broadcom STB I²C driver, polled.

9. **Scrambling and > 340 MHz modes** (7.3), which needs both 8 and the upper
   PHY rate bands from 9.3.

10. **HDMI1 as a second display.** Everything above is per-port; the second
    port needs its own HVS channel, COB slice and UPM allocations, and shares
    the `hd` block with port 0 at different offsets.


## 14. Open items

* **PHY analog settings for the 222–297 MHz and 297–597 MHz bands** (9.3) —
  blocks anything above 1080p60. Requires a board that boots into such a mode,
  or documentation.
* **C0 (`VERSION == 0x53`) register layout** is written down here but untested;
  all AROS hardware to date is D0.
* **PV FIFO fill level** — inherited from the firmware rather than derived.
  A formula over FIFO depth, pixel format and `ppc` presumably exists.
* **Interlaced output** is specified above but is not on the roadmap and has
  never been exercised on this SoC by AROS.
* **HDMI infoframes** (AVI, audio, vendor-specific) are only sketched. The
  packet RAM layout at `+0x703800` needs its own pass; without a correct AVI
  infoframe some sinks will pick the wrong aspect ratio or colour range.
* **HDR / deep colour** — the registers are identified (`DEEP_COLOR_CONFIG_1`,
  GCP) but 10/12 bpc has not been thought through.


## 15. Captured boot state

Pi 500+ (2712 D0), HDMI0, firmware boot mode 1920×1080@60 (CEA VIC 16),
read with `raspi-dispdump` on 2026-09-27. No read faulted.

**Constants** — use these where sections 7.2 and 9.3 say "read back":

```
PLL_MISC_0..8   810c6000 00b8c451 46402e31 00b8c005 42410261
                cc021001 c8301c80 b0804444 f80f8000
CTL_0/1/2/CK    80828700 on all four lanes (band < 222 MHz)
CSC coef        f2390796 f0041404 40278008 20ad8585 347ccad1 200f03ae
CSC_CTL         0000003b, CSC_CHANNEL_CTL 00000000
```

**Confirmed as specified:** HVS CONTROL `802000f0` (HVS_EN, PF_LINES 8,
MAX_REQS 15), PRI_MAP all ones, the COB partition of 5.6 exactly (ch2 0..3840,
ch1 3856..19200, ch0 19216..34560), UBM 1024 × 256 B, CXM 4096 words.
PV0 runs 2 pixels/clock (ODD_TIMING clear) with halved horizontal counts, MUX_CFG
`8 << 2`, CLK_SELECT 0. PHY: REFCLK `0x2036`, POST_KDIV CLK0_SEL 2 / KDIV 1,
VCOCLK_DIV EN | 7, PLL_CFG 0, TMDS_CLK_WORD_SEL 0, POWERUP_CTL `0x1cf`, and
RM_OFFSET `0x98100000` — which is exactly the 9.1 arithmetic for 148.5 MHz
(VCO 10.395 GHz). DVP SW_INIT and MISC_CONFIG both 0 while running.

Firmware clocks: HSM (13) 648 MHz, PIXEL_BVB (14) 324 MHz — far above the
minimums of section 3. PIXEL (9) reports rate 0, measured 148.5 MHz.

**Where the firmware differs from this document.** Each of these produces a
working picture, so the firmware's value is at least a valid choice:

| Register | Section says | Firmware has |
|---|---|---|
| PV CONTROL | CLR_AT_START \| TRIGGER_UNDERFLOW \| WAIT_HSTART | `07174001`: CLR_AT_START only; FIFO_LEVEL 46, FIFO_LEVEL_HIGH 3, and bit 24 set (not described) |
| PV PIPE_INIT_CTRL | EN \| WIDTH 1 \| IDLE 1 | `00000101` — IDLE 0 |
| HDMI VERTA | VFP = vsync_start − vdisplay (4) | VFP **0**; VERTB0/1 VSPO 0 |
| DEEP_COLOR_CONFIG_1 | INIT_PACK_PHASE 2, COLOR_DEPTH 0 | `00000004` — pack phase 0, depth code 4 (the GCP "24 bpp" code) |
| GCP_CONFIG | bit 31 GCP_ENABLE | `00000003`, bit 31 clear |
| dvp CLOCK_STOP | 0 while running | `00000001` while running |
| VEC_INTERFACE_XBAR | `0x354021` for RGB | `00543210` (identity) |
| PHY RESET_CTL | `0x7f` | `0x4f` — bits 4 and 5 are not writable; `0x7f` reads back `0x4f`, so both are the same |
| PLL_RESET_CTL | — | `1`: PLL_RESETB set, PLLPOST_RESETB clear |

**Correction 2026-09-28: the firmware's coefficient registers hold noise.**
A second read-out, after a boot in which nothing wrote them, gave
`f03b0792 f0800404 0086a008 20e88505 245cca51 214f03ae` — a few bits off the
values below. With CSC_CTL `3b` (against `07` wherever a real matrix is
loaded) the CSC is most likely bypassed and full-range RGB goes out as is,
while the firmware's AVI infoframe says VIC 16, Q = default, i.e. limited range
for a CEA format. The paragraph below is kept for the record.

**The CSC is not an identity matrix.** The six coefficient words do not decode
to identity, or to any standard RGB/YCbCr matrix, in any obvious 16-bit fixed-point
format (two's complement or sign-magnitude, 11 to 14 fraction bits). The claim
in 7.2 that the firmware leaves a full-range RGB path is therefore
**unverified**. This sink advertises YCbCr 4:4:4 and 4:2:2, so the firmware may
be sending YCbCr. Treat CSC_CTL, the coefficients and VEC_INTERFACE_XBAR as one
set: keep all of them as found, and do not mix them with values from 7.2 until
the coefficient format is known.

**Pixelvalve takeover (step 3).** Stopping PV0 with the 10.2 steps 1, 2 and 5
and restarting it with 10 steps 14-16 works with the HDMI controller and PHY
left running; no HVS channel reset and no FIFO recentre were needed. 1 ppc +
ODD_TIMING, as 6.1 describes, runs at the same 148.5 MHz. PV STAT (`+0x2c`,
not described above) read `0x644` after boot and `0x444` after the first
reset; bit 9 looks like a latched event.

**First mode set (step 5).** What 720p60 needed beyond steps 3 and 4: HVS
channel 0 RESET + disable, wait for STATUS MODE 0, LPTRS to a list whose plane
has the new extent, CTRL0 = ENB | new FWIDTH/LINES; the PHY at vco_div 13
(RM_OFFSET `96580000`); the HDMI timing registers by the 7.1 formulas (VFP
included, unlike the firmware's 0); the pixelvalve at 1 ppc + ODD_TIMING. DL
followed LPTRS as soon as the channel was re-enabled. Not touched and not
needed: DVP reset and clock gates, SCHEDULER_CONTROL, VID_CTL, CSC, the HSM
and BVB clocks (648 / 324 MHz), the AVI infoframe (still VIC 16 — this sink
did not mind). The FIFO recentre's `& 0xefff` mask clears FIFO_CTL bits 16
and 18 (`00054001` → `00004001`); they appear to be sticky status.

**Mode list and switching (step 6).** Sync polarity needs both the HDMI HORZA
POS bits and hd VID_CTL VSYNC_LOW/HSYNC_LOW (bits 28/27); with both set the
sink took 640×480 −h −v. vco_div spans 39 (25.175 MHz) to 7 (146.25-148.5 MHz)
with the one set of lane words, so the < 222 MHz band holds across that range.
VID_CTL once read back `80090000` after a 640×480 round trip although
`80010000` had been written: bit 19 is set by the hardware (not described in
10) and clears again; no visible effect.

**Low-band lane words above 222 MHz (2026-09-27).** `modetest EXTRAPOLATE`
drove 2560×1440@60 (241.5 MHz, vco_div 4, RM_OFFSET `965c71c7`) with the
`80828700` lane words captured at 148.5 MHz. Pixel clock measured
241,503,664 Hz, 60 frames/s, and the sink (ASUS VG27AQL5A) showed a clean
picture. One sink and one cable only: this says the low-band words *can* hold
at 241.5 MHz, not that the 222-297 MHz band needs no settings of its own.

**Measured on the hardware at 2560×1440@60 (241.5 MHz), 2026-09-27**, with the
PHY programmed for that rate by another operating system and read back:

```
CTL_0/1/2       c0870000     ext 12, int source on (0), term 1, main tap 0
CTL_CK          c0870800     as the data lanes plus bit 11 (INT_CURRENT_SRC_HS_EN)
PLL_MISC_0..8   identical to the 148.5 MHz capture — confirmed mode-independent
VCOCLK_DIV      00000404     RM_OFFSET 965c71c7 — exactly the 9.1 arithmetic
POST_KDIV 9, REFCLK 2036, RESET_CTL 4f, POWERUP 1cf, TMDS_CLK_WORD_SEL 0
```

The low-band words therefore *are* wrong for this band; the sink above was
simply tolerant. The same read-back also shows an RGB path: CSC_CTL `07`,
coefficients `00002000 00000000 20000000 00000000 00000000 00002000` (identity;
s2.13, the higher-numbered coefficient in the upper half), CHANNEL_CTL 0,
VEC_INTERFACE_XBAR `354021` — i.e. section 7.2 as written. The firmware's boot
path (CSC_CTL `3b`) is a different one. Also: GCP_CONFIG `80000003`, GCP_WORD_1
`10`, DEEP_COLOR_CONFIG_1 `200`, CLOCK_STOP 0, VID_CTL `d0010000` (adds
UNDERFLOW_ENABLE), HDMI VERTA VFP written as **0**, VERTB1 VSPO = htotal / 2.

**Lane settings by band, measured the same way:**

| TMDS | Mode | CTL_0/1/2 | CTL_CK | VCOCLK_DIV | RM_OFFSET |
|---|---|---|---|---|---|
| 148.5 MHz | 1920×1080@60 (firmware boot) | `80828700` | `80828700` | `407` | `98100000` |
| 241.5 MHz | 2560×1440@60 | `c0870000` | `c0870800` | `404` | `965c71c7` |
| 297 MHz | 1920×1080@120 | `c0870000` | `c0870800` | `403` | `94a00000` |
| 593.7 MHz | 2560×1440@144 | `848f8700` | `849f8f00` | `402` | `9b7c71c7` |

* 297 MHz belongs to the middle band. Its upper edge is inclusive.
* Top band: ext 8, term 3, int source on at 8, main tap 7, SLEW_RATE_CTL
  set; the clock lane adds EXT_CURRENT_SRC_HS_EN (bit 20) and
  INT_CURRENT_SRC_HS_EN (bit 11).
* Every VCOCLK_DIV/RM_OFFSET pair is exactly the 9.1 arithmetic.
* At 593.7 MHz: SCRAMBLER_CTL `11f80291` (bit 0 set), TMDS_CLK_WORD_SEL 3 —
  7.3 and 9.2 as written. The sink side (SCDC) is not visible in these registers.
* CEA formats (1080p) run limited range: CSC `00001b80 04000000 1b800000
  04000000 00000000 04001b80` — 219/255 on the diagonal, the offset in the
  fourth column. The PC format (1440p) runs identity, full range.
* The low band read back the same way at 1920×1080@60 (VCOCLK_DIV `407`,
  RM_OFFSET `98100000`) is `80828700` on all four lanes — identical to what the
  firmware programs. All three bands are therefore settled. That read-back also
  runs the RGB identity CSC (not limited range) and VID_CTL `d8010000`.

**Pixelvalve at 2560×1440@144 (593.7 MHz), read back the same way:** CONTROL
`00177001`, V_CONTROL `20000003`, HORZA `00480020`, HORZB `00080a00`, VERTA
`00460008`, VERTB `001905a0`, STAT `444`. So 1 ppc + ODD_TIMING with unhalved
counts (6.1) holds at the top of the range. CONTROL differs from the firmware's
`07174001`: WAIT_HSTART, TRIGGER_UNDERFLOW and CLR_AT_START all set (as in 6.2),
FIFO_LEVEL 46 but FIFO_LEVEL_HIGH 0 and bit 24 clear.

**HVS at 2560×1440@144, read back the same way:** CONTROL `802000f0` and
PRI_MAP all ones as the firmware left them; DISP0 CTRL0 `89ff059f`; the COB
partition of 5.6 unchanged on all three channels. CTRL1 `0` (no background
fill), BGND1 `fff00000`. QOS0-2 `100` and PROF0-2 `7fc00` at channel `+0x24`
/ `+0x28` — the firmware's values there have not been read. Nothing in the
HVS changes with the pixel rate.

**Scrambled modes (step 9), 2026-09-27.** `modetest` drove 2560×1440@144
(593.7 MHz, 146 frames/s) and @120 (497.75 MHz, 122 frames/s) on the ASUS
with a clean picture, and switched back cleanly. Order used: stop the PV and
HVS channel, SCDC Source_Version (`0x02`) = 1 and TMDS_Config (`0x20`) = 3,
PHY with the top-band lanes and TMDS_CLK_WORD_SEL 3, HDMI timings,
SCRAMBLER_CTL bit 0, start the PV, FIFO recentre, then poll Scrambler_Status
(`0x21`) bit 0. Going back: stop, clear SCRAMBLER_CTL bit 0, TMDS_Config = 0,
the rest. Observations: this sink reports SCDC version 3; TMDS_Config read
`03` before anything was written and again after we had written `00` —
something else (the firmware, which talks SCDC at boot, or the sink) sets it,
so write it explicitly and re-check it rather than trusting it. Status_Flags
read right after the start showed `03` (clock and channel 0 locked); channels
1-2 had not locked yet at that instant.

**Packet RAM layout (confirmed 2026-09-28)** against the infoframes another
operating system reported for the same link: slot *n* (stride `0x24`, 9 words)
holds infoframe type `0x80 + n` — vendor in 1, AVI in 2, SPD in 3, audio in 4.
Word 0 = HB0 | HB1 << 8 | HB2 << 16; then four 7-byte subpackets, each as a word
of PB bytes 0-3 and a word of bytes 4-6 (top byte 0 — the hardware adds the BCH
parity). RAM_PACKET_CONFIG bit *n* enables slot *n*, bit 16 the path; a slot's
RAM is locked while its bit is set (clear it, wait for RAM_PACKET_STATUS, write,
set it again). The firmware's own assignment differs: it keeps SPD in slot 4.
Measured AVI for a PC mode (2560×1440@60): `0d 12 08 08 00 40` = RGB, active
format present, underscan, same-as-picture, Q = full, VIC 0, YQ = full.
The firmware's boot set-up, which nothing replaces unless the driver does:
RAM_PACKET_CONFIG `00010014` (AVI in slot 2, SPD in slot 4, no vendor or audio
frame); AVI `27 10 a8 80 10 00` = RGB, BT.709, 16:9, IT content, Q = default,
**VIC 16** — sent unchanged whatever mode is set afterwards.

**Own colour path and AVI (2026-09-29, `modetest CSC=`).** Replacing the
firmware's with CSC_CTL `07`, VEC_INTERFACE_XBAR `354021` and either the
identity or the 219/255 + 16 matrix gives correct colours and black level with
the firmware-derived HVS plane (1280×720@50 limited, 2560×1440@60 and
1280×1024@60 full). An AVI built as RGB, active format, underscan, aspect
from the VIC (none for PC modes), Q/YQ from the range and the mode's VIC
reproduces the frames another operating system sends byte for byte
(`0428121e 00000013` for VIC 19 limited, `0808120d 00004000` for a PC mode).

