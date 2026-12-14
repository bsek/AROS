/*
    Copyright (C) 2013-2026, The AROS Development Team. All rights reserved.
*/

#ifndef BOOT_H_
#define BOOT_H_

#include <inttypes.h>
#include <sys/types.h>
#include <aros/kernel.h>

// Create some temporary storage in .bss for both stack and local allocations.
// Must match __boot_bootstacksize/__boot_boottagssize in bootmem.h:
// the taglist is placed at bm_padding2 - BOOT_STACK_SIZE - BOOT_TAGS_SIZE,
// which has to land on bm_boottags in struct bootmem.
#define BOOT_STACK_SIZE		(768 << 3)
#define BOOT_TAGS_SIZE          (64 << 4)
#define BOOT_TMP_SIZE		(256 * 1024)

#define MAX_BSS_SECTIONS        256

/*
 * Upper bound on an ELF's section count when its section-header table and
 * deltas[] array are held as VLAs on the boot stack. Two arrays of ~72
 * bytes/section share the stack with the call frames, so cap well below
 * BOOT_STACK_SIZE/72; /128 leaves ample headroom (real ROM modules use
 * ~11 sections). Raise BOOT_STACK_SIZE if this ever legitimately trips.
 */
#define BOOT_MAX_SHNUM          (BOOT_STACK_SIZE / 128)

void explicit_mem_init(void *, unsigned long);
size_t mem_avail();
size_t mem_used();
const char *remove_path(const char *in);
void aarch64_flush_cache(uintptr_t addr, uintptr_t length);
void aarch64_icache_invalidate(uintptr_t addr, uintptr_t length);
uintptr_t elf_get_ro_virt(void);

/* Appends to the kernel's taglist */
void boot_tag(IPTR tag, IPTR data);

/* Supplied by each platform's bootstrap. platform_early() runs before
 * serInit() and maps the MMIO, platform_late() after /memory is mapped. */
void platform_early(void *dtb);
void platform_init(void);
void platform_late(uint64_t first_mem_size);

/* From efi_stub.c, zero unless started by UEFI */
extern uintptr_t efi_pkg_start, efi_pkg_size, efi_kernel_top;
extern uintptr_t efi_fb_base, efi_fb_size;
extern uint32_t efi_fb_width, efi_fb_height, efi_fb_pitch, efi_fb_bpp;
extern uint32_t efi_fb_mask[4];

extern uint8_t __bootstrap_start;
extern uint8_t __bootstrap_end;

extern void *_binary_core_bin_start;
extern long *_binary_core_bin_end;
extern long _binary_core_bin_size;

void kprintf(const char *format, ...);

#define _STR(x)		#x
#define STR(x)		_STR(x)

#endif /* BOOT_H_ */
