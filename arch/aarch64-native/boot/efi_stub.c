/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.

    Desc: UEFI entry for the AArch64 bootstrap.

    The image carries a PE/COFF header (startup64.S), so firmware can start
    it as an EFI application. efi_main() takes what the DTB path gets from
    the loader: the device tree from the configuration table, the BSP
    package from the boot volume and memory to place the kernel in. Then it
    leaves boot services and moves to the bootstrap's identity map with the
    caches kept on; boot() takes it from there.
*/

#include <stdint.h>

#include "mmu.h"

typedef uint64_t efi_status_t;
typedef void *efi_handle_t;

#define EFI_SUCCESS             0
#define EFI_ALLOCATE_MAX_ADDRESS 1
#define EFI_LOADER_DATA         2
#define EFI_FILE_MODE_READ      1
#define EFI_MEMORY_WB           0x8

/* The kernel, its modules and the device tree copy go in here */
#define EFI_KERNEL_AREA         (32 << 20)

struct efi_guid
{
    uint32_t a;
    uint16_t b, c;
    uint8_t  d[8];
};

static const struct efi_guid FDT_GUID =
    { 0xb1b621d5, 0xf19c, 0x41a5, { 0x83, 0x0b, 0xd9, 0x15, 0x2c, 0x69, 0xaa, 0xe0 } };
static const struct efi_guid LOADED_IMAGE_GUID =
    { 0x5b1b31a1, 0x9562, 0x11d2, { 0x8e, 0x3f, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } };
static const struct efi_guid SIMPLE_FS_GUID =
    { 0x964e5b22, 0x6459, 0x11d2, { 0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } };
static const struct efi_guid FILE_INFO_GUID =
    { 0x09576e92, 0x6d3f, 0x11d2, { 0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } };
static const struct efi_guid GOP_GUID =
    { 0x9042a9de, 0x23dc, 0x4a38, { 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a } };

struct efi_text_output
{
    void *reset;
    efi_status_t (*output_string)(struct efi_text_output *, uint16_t *);
};

struct efi_config_table
{
    struct efi_guid guid;
    void *table;
};

struct efi_boot_services
{
    uint8_t hdr[24];
    void *raise_tpl, *restore_tpl;
    efi_status_t (*allocate_pages)(int, int, uint64_t, uint64_t *);
    void *free_pages;
    efi_status_t (*get_memory_map)(uint64_t *, void *, uint64_t *, uint64_t *, uint32_t *);
    efi_status_t (*allocate_pool)(int, uint64_t, void **);
    efi_status_t (*free_pool)(void *);
    void *create_event, *set_timer, *wait_for_event, *signal_event, *close_event, *check_event;
    void *install_protocol, *reinstall_protocol, *uninstall_protocol;
    efi_status_t (*handle_protocol)(efi_handle_t, const struct efi_guid *, void **);
    void *reserved, *register_protocol_notify, *locate_handle, *locate_device_path;
    void *install_configuration_table, *load_image, *start_image, *exit, *unload_image;
    efi_status_t (*exit_boot_services)(efi_handle_t, uint64_t);
    void *get_next_monotonic_count, *stall, *set_watchdog_timer;
    void *connect_controller, *disconnect_controller;
    void *open_protocol, *close_protocol, *open_protocol_information;
    void *protocols_per_handle, *locate_handle_buffer;
    efi_status_t (*locate_protocol)(const struct efi_guid *, void *, void **);
};

struct efi_system_table
{
    uint8_t hdr[24];
    uint16_t *firmware_vendor;
    uint32_t firmware_revision;
    void *con_in_handle, *con_in, *con_out_handle;
    struct efi_text_output *con_out;
    void *std_err_handle, *std_err, *runtime_services;
    struct efi_boot_services *boot_services;
    uint64_t nr_tables;
    struct efi_config_table *tables;
};

struct efi_loaded_image
{
    uint32_t revision;
    void *parent, *system_table;
    efi_handle_t device;
};

struct efi_file
{
    uint64_t revision;
    efi_status_t (*open)(struct efi_file *, struct efi_file **, uint16_t *, uint64_t, uint64_t);
    efi_status_t (*close)(struct efi_file *);
    void *del;
    efi_status_t (*read)(struct efi_file *, uint64_t *, void *);
    void *write, *get_position, *set_position;
    efi_status_t (*get_info)(struct efi_file *, const struct efi_guid *, uint64_t *, void *);
};

struct efi_simple_fs
{
    uint64_t revision;
    efi_status_t (*open_volume)(struct efi_simple_fs *, struct efi_file **);
};

struct efi_gop_mode_info
{
    uint32_t version, width, height, pixel_format;
    uint32_t mask[4];                   /* red, green, blue, reserved */
    uint32_t pixels_per_scanline;
};

struct efi_gop_mode
{
    uint32_t max_mode, mode;
    struct efi_gop_mode_info *info;
    uint64_t info_size;
    uint64_t fb_base, fb_size;
};

struct efi_gop
{
    efi_status_t (*query_mode)(struct efi_gop *, uint32_t, uint64_t *, struct efi_gop_mode_info **);
    efi_status_t (*set_mode)(struct efi_gop *, uint32_t);
    void *blt;
    struct efi_gop_mode *mode;
};

struct efi_memory_desc
{
    uint32_t type;
    uint32_t pad;
    uint64_t phys, virt, pages, attr;
};

/* For boot(): all zero when the loader was not UEFI */
uintptr_t efi_pkg_start, efi_pkg_size, efi_kernel_top;
uintptr_t efi_fb_base, efi_fb_size;
uint32_t efi_fb_width, efi_fb_height, efi_fb_pitch, efi_fb_bpp;
uint32_t efi_fb_mask[4];                /* red, green, blue, reserved */

static struct efi_text_output *conout;

static void efi_puts(const char *s)
{
    uint16_t buf[128];
    int i = 0;

    while (*s && i < 120)
    {
        if (*s == '\n')
            buf[i++] = '\r';
        buf[i++] = *s++;
    }
    buf[i] = 0;
    conout->output_string(conout, buf);
}

static int guid_eq(const struct efi_guid *a, const struct efi_guid *b)
{
    const uint8_t *p = (const uint8_t *)a, *q = (const uint8_t *)b;
    int i;

    for (i = 0; i < sizeof(*a); i++)
        if (p[i] != q[i])
            return 0;
    return 1;
}

/* The package, from the root of the volume this image came from */
static int efi_load_package(struct efi_boot_services *bs, efi_handle_t image)
{
    static uint16_t name[] = { 'a','r','o','s','-','a','a','r','c','h','6','4','-','b','s','p','.','r','o','m',0 };
    struct efi_loaded_image *li;
    struct efi_simple_fs *fs;
    struct efi_file *root, *file;
    uint64_t info[64], infosz = sizeof(info), size;
    void *buf;
    int ok = 0;

    if (bs->handle_protocol(image, &LOADED_IMAGE_GUID, (void **)&li) != EFI_SUCCESS ||
        bs->handle_protocol(li->device, &SIMPLE_FS_GUID, (void **)&fs) != EFI_SUCCESS ||
        fs->open_volume(fs, &root) != EFI_SUCCESS)
        return 0;

    if (root->open(root, &file, name, EFI_FILE_MODE_READ, 0) == EFI_SUCCESS)
    {
        /* EFI_FILE_INFO.FileSize */
        if (file->get_info(file, &FILE_INFO_GUID, &infosz, info) == EFI_SUCCESS &&
            (size = info[1]) &&
            bs->allocate_pool(EFI_LOADER_DATA, size, &buf) == EFI_SUCCESS &&
            file->read(file, &size, buf) == EFI_SUCCESS)
        {
            efi_pkg_start = (uintptr_t)buf;
            efi_pkg_size = size;
            ok = 1;
        }
        file->close(file);
    }
    root->close(root);

    return ok;
}

/* Firmware often starts in a small default mode: take the largest */
static void efi_gop_largest(struct efi_boot_services *bs, struct efi_gop *gop)
{
    struct efi_gop_mode_info *mi;
    uint64_t size, best = 0;
    uint32_t m, pick = gop->mode->mode;

    for (m = 0; m < gop->mode->max_mode; m++)
    {
        if (gop->query_mode(gop, m, &size, &mi) != EFI_SUCCESS)
            continue;
        /* Formats 0-2 have a linear framebuffer */
        if (mi->pixel_format <= 2 && (uint64_t)mi->width * mi->height > best)
        {
            best = (uint64_t)mi->width * mi->height;
            pick = m;
        }
        bs->free_pool(mi);
    }

    if (pick != gop->mode->mode)
        gop->set_mode(gop, pick);
}

/* The mode the firmware set; the protocol is gone after boot services */
static void efi_collect_gfx(struct efi_boot_services *bs)
{
    struct efi_gop *gop;
    struct efi_gop_mode_info *mi;
    uint32_t all;
    int i;

    if (bs->locate_protocol(&GOP_GUID, 0, (void **)&gop) != EFI_SUCCESS ||
        !gop->mode || !gop->mode->info)
        return;
    efi_gop_largest(bs, gop);
    mi = gop->mode->info;

    switch (mi->pixel_format)
    {
    case 0:                             /* RGBX in memory */
        efi_fb_mask[0] = 0x000000ff;
        efi_fb_mask[1] = 0x0000ff00;
        efi_fb_mask[2] = 0x00ff0000;
        efi_fb_mask[3] = 0xff000000;
        break;
    case 1:                             /* BGRX in memory */
        efi_fb_mask[0] = 0x00ff0000;
        efi_fb_mask[1] = 0x0000ff00;
        efi_fb_mask[2] = 0x000000ff;
        efi_fb_mask[3] = 0xff000000;
        break;
    case 2:                             /* bit masks */
        for (i = 0; i < 4; i++)
            efi_fb_mask[i] = mi->mask[i];
        break;
    default:                            /* Blt only: no framebuffer */
        return;
    }

    /* Whole bytes covering every mask */
    all = efi_fb_mask[0] | efi_fb_mask[1] | efi_fb_mask[2] | efi_fb_mask[3];
    for (efi_fb_bpp = 32; efi_fb_bpp > 8; efi_fb_bpp -= 8)
        if (all & (0xffU << (efi_fb_bpp - 8)))
            break;

    efi_fb_width = mi->width;
    efi_fb_height = mi->height;
    efi_fb_pitch = mi->pixels_per_scanline * (efi_fb_bpp >> 3);
    efi_fb_size = gop->mode->fb_size;
    efi_fb_base = gop->mode->fb_base;
}

uintptr_t efi_main(efi_handle_t image, struct efi_system_table *st)
{
    struct efi_boot_services *bs = st->boot_services;
    void *fdt = 0;
    uint8_t *map = 0;
    uint64_t mapsize = 0, mapkey, descsize, off, kernel;
    uint32_t descver;
    uint64_t el;
    int i;

    conout = st->con_out;
    efi_puts("AROS/AArch64 UEFI bootstrap\n");

    for (i = 0; i < st->nr_tables; i++)
        if (guid_eq(&st->tables[i].guid, &FDT_GUID))
            fdt = st->tables[i].table;
    if (!fdt)
    {
        efi_puts("AROS: the firmware provides no device tree\n");
        return 0;
    }

    if (!efi_load_package(bs, image))
    {
        efi_puts("AROS: cannot load aros-aarch64-bsp.rom from the boot volume\n");
        return 0;
    }

    efi_collect_gfx(bs);

    /* Below 4GB, in the first range */
    kernel = 0xffffffffUL;
    if (bs->allocate_pages(EFI_ALLOCATE_MAX_ADDRESS, EFI_LOADER_DATA,
                           EFI_KERNEL_AREA >> 12, &kernel) != EFI_SUCCESS)
    {
        efi_puts("AROS: no memory for the kernel\n");
        return 0;
    }
    efi_kernel_top = kernel + EFI_KERNEL_AREA;

    /* Size the map, then fetch it with room for the pool it lives in */
    bs->get_memory_map(&mapsize, map, &mapkey, &descsize, &descver);
    mapsize += 8 * descsize;
    if (bs->allocate_pool(EFI_LOADER_DATA, mapsize, (void **)&map) != EFI_SUCCESS ||
        bs->get_memory_map(&mapsize, map, &mapkey, &descsize, &descver) != EFI_SUCCESS)
        return 0;

    efi_puts(efi_fb_base ? "AROS: framebuffer found, leaving boot services\n"
                         : "AROS: leaving boot services\n");
    if (bs->exit_boot_services(image, mapkey) != EFI_SUCCESS)
    {
        /* The map changed underneath: once more */
        mapsize += 8 * descsize;
        if (bs->get_memory_map(&mapsize, map, &mapkey, &descsize, &descver) != EFI_SUCCESS ||
            bs->exit_boot_services(image, mapkey) != EFI_SUCCESS)
            return 0;
    }

    /* Write-back memory is RAM, everything else Device */
    mmu_init_efi();
    for (off = 0; off + descsize <= mapsize; off += descsize)
    {
        struct efi_memory_desc *d = (struct efi_memory_desc *)(map + off);
        uint64_t start = d->phys, end = d->phys + (d->pages << 12);

        if (!(d->attr & EFI_MEMORY_WB))
            continue;
        if (start < 0x100000000UL)
        {
            mmu_map_section(start, start, (end < 0x100000000UL ? end : 0x100000000UL) - start, 1, 1, 3, 1);
            start = 0x100000000UL;
        }
        if (end > start)
        {
            /* Above 4GB the tables have 1GB blocks only */
            start &= ~((1UL << 30) - 1);
            end = (end + (1UL << 30) - 1) & ~((1UL << 30) - 1);
            mmu_map_section(start, start, end - start, 1, 1, 3, 1);
        }
    }

    asm volatile ("mrs %0, CurrentEL" : "=r"(el));
    mmu_enter_efi((el >> 2) & 3);

    return (uintptr_t)fdt;
}
