/*
 * AArch64 linker script for the AROS QEMU virt boot image
 *
 * QEMU loads it at a 2MB-aligned RAM address + text_offset.
 */
OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)

SECTIONS
{
    /* Position independent: startup64.S relocates it where it was loaded */
    . = 0;

    __bootstrap_start = . ;

    .text :
    {
        *(.aros.startup)
        *(.text)
        *(.text.*)
        *(.stub)
        *(.gnu.warning)
        *(.gnu.linkonce.t.*)
    }

    .rodata ALIGN(0x1000) :
    {
        *(.rodata)
        *(.rodata.*)
        *(.gnu.linkonce.r.*)
    }
    .rodata1 : { *(.rodata1) }

    .dynsym             : { *(.dynsym) }
    .dynstr             : { *(.dynstr) }
    .hash               : { *(.hash) }
    .gnu.hash           : { *(.gnu.hash) }
    .rela.dyn :
    {
        __rela_start = . ;
        *(.rela.dyn)
        *(.rela.*)
        __rela_end = . ;
    }

    .data ALIGN(0x1000) :
    {
        __data_start = . ;
        *core.bin.o(.data)
        *(.data)
        *(.data.*)
        *(.gnu.linkonce.d.*)
    }

    .dynamic            : { *(.dynamic) }
    .got                : { *(.got) *(.got.plt) }

    .data1              : { *(.data1) }
    .eh_frame           : { KEEP (*(.eh_frame)) }
    .gcc_except_table   : { *(.gcc_except_table) }

    .sdata ALIGN(0x1000) :
    {
        *(.sdata)
        *(.sdata.*)
        *(.gnu.linkonce.s.*)
    }

    __data_end = . ;
    __bss_start = . ;

    .sbss ALIGN(0x1000) :
    {
        *(.sbss)
        *(.sbss.*)
        *(.gnu.linkonce.sb.*)
        *(.scommon)
    }

    .bss ALIGN(0x1000) :
    {
        *(.bss)
        *(.bss.*)
        *(.gnu.linkonce.b.*)
        *(COMMON)
    }

    _end = . ;

    __bootstrap_end = . ;
    __boot_image_size = __bootstrap_end - __bootstrap_start;

    /* PE/COFF section sizes for startup64.S; the headers take the first page */
    __pe_text_size = __data_start - __bootstrap_start - 0x1000;
    __pe_data_rawsize = __data_end - __data_start;
    __pe_data_size = _end - __data_start;
}
