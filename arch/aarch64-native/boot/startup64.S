/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: AArch64 bootstrap entry
*/

    .section .aros.startup, "ax"
    .globl _start
    .globl bootstrap
    .type _start, %function
    .type bootstrap, %function

    /*
     * EL2 -> EL1 transition macro per ARM Architecture Reference Manual (DDI 0487).
     *
     * Configures EL2 to allow EL1 access to timers and FP/SIMD,
     * sets EL1 execution state to AArch64, disables coprocessor traps,
     * and returns to EL1 via eret with SCTLR_EL1 = \sctlr.
     */
    .macro el2_to_el1, tmp1, tmp2, sctlr

    /* D13.2.27: enable EL1 physical and virtual counter access */
    mrs     \tmp1, cnthctl_el2
    orr     \tmp1, \tmp1, #0x3
    msr     cnthctl_el2, \tmp1
    msr     cntvoff_el2, xzr

    /* D13.2.141/142: copy MIDR/MPIDR to virtualization registers */
    mrs     \tmp1, midr_el1
    mrs     \tmp2, mpidr_el1
    msr     vpidr_el2, \tmp1
    msr     vmpidr_el2, \tmp2

    /* D13.2.30: disable all coprocessor traps to EL2 */
    mov     \tmp1, #0x33FF
    msr     cptr_el2, \tmp1
    msr     hstr_el2, xzr

    /* D13.2.36: enable FP/SIMD at EL1 (FPEN bits [21:20] = 0b11) */
    mov     \tmp1, #(3 << 20)
    msr     cpacr_el1, \tmp1

    /* D13.2.47: EL1 executes in AArch64 (RW bit [31] = 1) */
    mov     \tmp1, #(1 << 31)
    msr     hcr_el2, \tmp1

    /* D13.2.113 */
    msr     sctlr_el1, \sctlr

    /* D13.2.109: return to EL1h (M[3:0]=0b0100) with DAIF masked */
    mov     \tmp1, #0x3C5
    msr     spsr_el2, \tmp1
    adr     \tmp1, 1f
    msr     elr_el2, \tmp1
    eret
1:
    .endm

#define IMAGE_FILE_MACHINE_ARM64    0xAA64
#define IMAGE_SUBSYSTEM_EFI_APP     10
#define PE_OPT_MAGIC_PE32PLUS       0x020b
/* CODE | EXECUTE | READ */
#define SCN_TEXT_FLAGS              0x60000020
/* INITIALIZED_DATA | READ | WRITE */
#define SCN_DATA_FLAGS              0xC0000040

_start:
bootstrap:
    /* arm64 Image header: loaders that know it (QEMU, U-Boot booti) put
     * the image at a 2MB-aligned base + text_offset and pass the DTB in x0.
     * It doubles as the DOS stub of a PE/COFF header for UEFI. */
    .long   0xfa405a4d                  /* code0: "MZ", ccmp x18, #0, #0xd, pl */
    b       boot_entry                  /* code1 */
    .quad   0x80000                     /* text_offset */
    .quad   __boot_image_size           /* image_size, from the ldscript */
    .quad   0x2                         /* flags: LE, 4KB pages */
    .quad   0, 0, 0
    .ascii  "ARM\x64"                   /* magic */
    .long   pe_header - _start          /* PE header offset */

pe_header:
    .ascii  "PE\0\0"
    .short  IMAGE_FILE_MACHINE_ARM64
    .short  2                           /* NumberOfSections */
    .long   0                           /* TimeDateStamp */
    .long   0                           /* PointerToSymbolTable */
    .long   0                           /* NumberOfSymbols */
    .short  section_table - optional_header
    .short  0x0206                      /* EXECUTABLE|LINE_NUMS_STRIPPED|DEBUG_STRIPPED */
optional_header:
    .short  PE_OPT_MAGIC_PE32PLUS
    .byte   0x02, 0x14                  /* linker version */
    .long   __pe_text_size              /* SizeOfCode */
    .long   __pe_data_rawsize           /* SizeOfInitializedData */
    .long   0                           /* SizeOfUninitializedData */
    .long   efi_entry - _start          /* AddressOfEntryPoint */
    .long   efi_header_end - _start     /* BaseOfCode */
    .quad   0                           /* ImageBase */
    .long   0x1000                      /* SectionAlignment */
    .long   0x1000                      /* FileAlignment */
    .short  0, 0, 0, 0, 0, 0            /* OS, image, subsystem versions */
    .long   0                           /* Win32VersionValue */
    .long   _end - _start               /* SizeOfImage */
    .long   efi_header_end - _start     /* SizeOfHeaders */
    .long   0                           /* CheckSum */
    .short  IMAGE_SUBSYSTEM_EFI_APP
    .short  0                           /* DllCharacteristics */
    .quad   0, 0, 0, 0                  /* stack and heap reserve/commit */
    .long   0                           /* LoaderFlags */
    .long   (section_table - .) / 8     /* NumberOfRvaAndSizes */
    .quad   0, 0, 0, 0, 0, 0            /* no exports, imports or base relocations */

    /* Code and data apart: the firmware may map the image W^X */
section_table:
    .ascii  ".text\0\0\0"
    .long   __pe_text_size              /* VirtualSize */
    .long   efi_header_end - _start     /* VirtualAddress */
    .long   __pe_text_size              /* SizeOfRawData */
    .long   efi_header_end - _start     /* PointerToRawData */
    .long   0, 0                        /* relocations, line numbers */
    .short  0, 0
    .long   SCN_TEXT_FLAGS

    .ascii  ".data\0\0\0"
    .long   __pe_data_size              /* VirtualSize, .bss included */
    .long   __data_start - _start       /* VirtualAddress */
    .long   __pe_data_rawsize           /* SizeOfRawData */
    .long   __data_start - _start       /* PointerToRawData */
    .long   0, 0
    .short  0, 0
    .long   SCN_DATA_FLAGS

    .balign 4096
efi_header_end:

boot_entry:
    /* Only let core 0 boot; secondary cores spin */
    mrs     x4, mpidr_el1
    and     x4, x4, #0xFF       /* Aff0 = core ID */
    cbnz    x4, secondary_spin

    /* Save DTB pointer (firmware passes it in x0) */
    mov     x20, x0

    bl      boot_relocate

    /* Check current exception level (bits [3:2]) */
    mrs     x0, CurrentEL
    lsr     x0, x0, #2
    cmp     x0, #3              /* EL3 */
    b.eq    from_el3
    cmp     x0, #2              /* EL2 */
    b.eq    from_el2
    b       at_el1              /* EL1 */

from_el3:
    mrs     x0, scr_el3
    orr     x0, x0, #(1 << 10)  /* RW bit - EL2 is AArch64 */
    orr     x0, x0, #(1 << 0)   /* NS bit - Non-secure */
    msr     scr_el3, x0
    mov     x0, #0x3c9          /* SPSR_EL3: EL2h, DAIF masked */
    msr     spsr_el3, x0
    adr     x0, from_el2
    msr     elr_el3, x0
    eret

from_el2:
    /* SCTLR_EL1 RES1 bits, MMU/caches off */
    movz    x2, #0x0800
    movk    x2, #0x30D0, lsl #16
    el2_to_el1 x0, x1, x2

at_el1:
    /* Ensure safe SCTLR_EL1 when entered directly at EL1 */
    movz    x0, #0x0800
    movk    x0, #0x30D0, lsl #16
    msr     sctlr_el1, x0
    isb

    /* A loader going by the Image header does not clear .bss. Bytes:
     * with the MMU off an unaligned wider store faults. */
    adrp    x0, __bss_start
    add     x0, x0, :lo12:__bss_start
    adrp    x1, _end
    add     x1, x1, :lo12:_end
1:  cmp     x0, x1
    b.hs    2f
    strb    wzr, [x0], #1
    b       1b
2:

    /* Dual stacks in .bss:
     * SP_EL1 = exception/IRQ stack, SP_EL0 = main bootstrap stack
     */
    msr     spsel, #1           /* select SP_EL1 */
    adrp    x0, boot_stack_el1
    add     x0, x0, :lo12:boot_stack_el1
    mov     sp, x0
    msr     spsel, #0           /* select SP_EL0 */
    adrp    x0, boot_stack_el0
    add     x0, x0, :lo12:boot_stack_el0
    mov     sp, x0

boot_continue:
    /* Install exception vector table */
    adr     x0, boot_vectors
    msr     vbar_el1, x0
    isb

    /* Enable FP/NEON (CPACR_EL1: FPEN = 0b11) */
    mov     x0, #(3 << 20)
    msr     cpacr_el1, x0
    isb

    /* Restore DTB pointer as first argument to boot() */
    mov     x0, x20

    /* Branch to C boot entry */
    bl      boot

    /* Should not return - hang if it does */
hang:
    wfe
    b       hang

secondary_spin:
    wfe
    b       secondary_spin

/*
 * The image is linked at 0 and runs where it was loaded: add the load
 * address to every R_AARCH64_RELATIVE target. No stack, x9-x14 only.
 */
boot_relocate:
    adr     x9, _start
    adrp    x10, __rela_start
    add     x10, x10, :lo12:__rela_start
    adrp    x11, __rela_end
    add     x11, x11, :lo12:__rela_end
1:  cmp     x10, x11
    b.hs    2f
    ldp     x12, x13, [x10], #16    /* r_offset, r_info */
    ldr     x14, [x10], #8          /* r_addend */
    cmp     w13, #1027              /* R_AARCH64_RELATIVE */
    b.ne    1b
    add     x14, x14, x9
    str     x14, [x9, x12]
    b       1b
2:  ret

/*
 * UEFI entry: x0 = image handle, x1 = system table, MMU and caches on.
 * efi_main() leaves boot services and switches to the bootstrap's own
 * identity map (at EL2 it only loads the EL1 registers). Caches stay on
 * throughout, so nothing the firmware left dirty in them can bite.
 */
efi_entry:
    stp     x29, x30, [sp, #-32]!
    mov     x29, sp
    stp     x0, x1, [sp, #16]
    bl      boot_relocate
    ldp     x0, x1, [sp, #16]
    bl      efi_main                /* the DTB, or 0 with boot services up */
    cbnz    x0, 1f
    ldp     x29, x30, [sp], #32
    mov     x0, #1                  /* EFI_LOAD_ERROR */
    orr     x0, x0, #(1 << 63)
    ret

1:  msr     daifset, #0xf
    mov     x20, x0
    mrs     x0, CurrentEL
    lsr     x0, x0, #2
    cmp     x0, #2
    b.ne    2f
    tlbi    vmalle1
    dsb     sy
    /* RES1 bits | I | C | M */
    movz    x2, #0x1805
    movk    x2, #0x30D0, lsl #16
    el2_to_el1 x0, x1, x2

    /* .bss came zeroed from the loader and holds efi_main's results */
2:  msr     spsel, #1
    adrp    x0, boot_stack_el1
    add     x0, x0, :lo12:boot_stack_el1
    mov     sp, x0
    msr     spsel, #0
    adrp    x0, boot_stack_el0
    add     x0, x0, :lo12:boot_stack_el0
    mov     sp, x0
    b       boot_continue

/*
 * Minimal exception vector table for bootstrap diagnostics.
 * Layout per ARM ARM D1.10.2: 4 groups x 4 vectors x 128 bytes.
 */
    .balign 2048
boot_vectors:
    /* Group 0: Current EL with SP_EL0 */
    b       boot_sync_handler   /* Synchronous */
    .balign 128
    b       hang                /* IRQ */
    .balign 128
    b       hang                /* FIQ */
    .balign 128
    b       hang                /* SError */
    .balign 128

    /* Group 1: Current EL with SP_ELx */
    b       boot_sync_handler   /* Synchronous */
    .balign 128
    b       hang                /* IRQ */
    .balign 128
    b       hang                /* FIQ */
    .balign 128
    b       hang                /* SError */
    .balign 128

    /* Group 2: Lower EL using AArch64 */
    b       hang
    .balign 128
    b       hang
    .balign 128
    b       hang
    .balign 128
    b       hang
    .balign 128

    /* Group 3: Lower EL using AArch32 */
    b       hang
    .balign 128
    b       hang
    .balign 128
    b       hang
    .balign 128
    b       hang
    .balign 128

boot_sync_handler:
    /* Decode and print exception registers via C helper */
    mrs     x0, esr_el1
    mrs     x1, elr_el1
    mrs     x2, far_el1
    bl      boot_exception_handler
    b       hang

    .section .bss
    .balign 16
    .space  0x4000
boot_stack_el1:
    .space  0x10000
boot_stack_el0:

    .section .text
    .byte 0
    /* Assemblers do not concatenate adjacent string literals (C does);
     * emit the pieces with .ascii and terminate with .asciz. */
    .ascii "$VER: aros-aarch64.img v40.46 ("
    .ascii __DATE__
    .asciz ")"
    .byte 0
