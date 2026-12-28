/*
    Copyright (C) 2026, The AROS Development Team. All rights reserved.
*/

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "misc.h"
#include "aarch64.h"

#define REACH       ((int64_t)1 << 27)  /* of a branch, to either side */
#define SLACK       ((int64_t)1 << 20)  /* room for the jumps themselves */
#define SLOT        16
#define NOP         0xd503201fu

#define ET_REL      1
#define EM_AARCH64  183
#define SHT_SYMTAB  2
#define SHT_RELA    4
#define SHT_NOBITS  8
#define SHT_GROUP   17
#define SHT_SYMTAB_SHNDX    18
#define SHT_LLVM_ADDRSIG    0x6fff4c03
#define SHF_EXECINSTR       4
#define SHN_LORESERVE       0xff00
#define SHN_XINDEX          0xffff
#define STB_LOCAL   0
#define STB_GLOBAL  1
#define STT_SECTION 3
#define R_AARCH64_ABS64     257
#define R_AARCH64_JUMP26    282
#define R_AARCH64_CALL26    283

#define IS_BRANCH(r) ((r)->type == R_AARCH64_CALL26 || (r)->type == R_AARCH64_JUMP26)

struct ehdr {
    uint8_t ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, phoff, shoff;
    uint32_t flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};
struct shdr {
    uint32_t name, type;
    uint64_t flags, addr, offset, size;
    uint32_t link, info;
    uint64_t align, entsize;
};
struct sym {
    uint32_t name;
    uint8_t info, other;
    uint16_t shndx;
    int64_t value;
    uint64_t size;
};
struct rela {
    int64_t offset;
    uint32_t type, sym;
    int64_t addend;
};

struct program {
    struct ehdr *eh;
    struct shdr *sh;
    uint8_t **body;         /* the contents of each section */
    uint32_t shnum, symtab;
    struct sym *syms;
    size_t nsyms;
    const char *strings;
};

struct jump {
    uint32_t section, sym;
    int64_t target;         /* in the section */
};

static const char *path;

static void bad(const char *why)
{
    remove(path);       /* or make takes it for finished */
    fatal(path, why);
}

static void *read_at(FILE *f, uint64_t offset, uint64_t size)
{
    void *p = xmalloc(size + 1);

    if (fseeko(f, offset, SEEK_SET) != 0 || fread(p, 1, size, f) != size)
        bad("cannot read the linker output");
    ((char *)p)[size] = '\0';
    return p;
}

static void put(FILE *f, const void *data, uint64_t size)
{
    if (size && fwrite(data, 1, size, f) != size)
        bad(strerror(errno));
}

static int is_program(const struct ehdr *eh)
{
    static const uint16_t one = 1;

    /* The structures above have the byte order of the file */
    return *(const uint8_t *)&one && memcmp(eh->ident, "\177ELF\2\1", 6) == 0
        && eh->type == ET_REL && eh->machine == EM_AARCH64;
}

static int by_target(const void *a, const void *b)
{
    const struct jump *x = a, *y = b;

    if (x->section != y->section)
        return x->section < y->section ? -1 : 1;
    return (x->target > y->target) - (x->target < y->target);
}

static int by_name(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

/* The symbols that begin a code section of the object, by name. The names of
   local ones can occur more than once. */
static const char **section_starts(const char *object, size_t *count)
{
    struct ehdr *eh;
    struct shdr *sh;
    struct sym *syms;
    uint32_t *xindex = NULL;
    const char *strings, **starts;
    uint64_t shnum, nsyms, i, symtab = 0;
    FILE *f = fopen(object, "rb");

    if (f == NULL)
        fatal(object, strerror(errno));
    eh = read_at(f, 0, sizeof(*eh));
    sh = read_at(f, eh->shoff, sizeof(*sh));
    /* 65280 sections or more are counted in the first section header */
    shnum = eh->shnum ? eh->shnum : sh->size;
    free(sh);
    sh = read_at(f, eh->shoff, shnum * sizeof(*sh));
    for (i = 1; i < shnum; i++)
    {
        if (sh[i].type == SHT_SYMTAB)
            symtab = i;
        if (sh[i].type == SHT_SYMTAB_SHNDX)
            xindex = read_at(f, sh[i].offset, sh[i].size);
    }
    syms = read_at(f, sh[symtab].offset, sh[symtab].size);
    nsyms = sh[symtab].size / sizeof(*syms);
    strings = read_at(f, sh[sh[symtab].link].offset, sh[sh[symtab].link].size);
    fclose(f);

    starts = xmalloc((nsyms + 1) * sizeof(*starts));
    *count = 0;
    for (i = 0; i < nsyms; i++)
    {
        uint32_t section = syms[i].shndx;

        if (section == SHN_XINDEX && xindex)
            section = xindex[i];
        else if (section >= SHN_LORESERVE)
            continue;
        if (section && section < shnum && (sh[section].flags & SHF_EXECINSTR)
            && syms[i].value == 0 && (syms[i].info >> 4) != STB_LOCAL)
            starts[(*count)++] = strings + syms[i].name;
    }
    qsort(starts, *count, sizeof(*starts), by_name);
    free(eh);
    free(sh);
    free(syms);
    free(xindex);
    return starts;
}

/*
 * Where the jumps can go: the symbol that begins a section nearest to the
 * middle. The branches the assembler resolved stay inside a section, so none
 * of them crosses that point.
 */
static struct sym *find_cut(const struct program *p, uint32_t text, const char *object)
{
    size_t count, i;
    const char **starts = section_starts(object, &count);
    int64_t size = p->sh[text].size, nearest = size;
    struct sym *best = NULL;

    for (i = 0; i < p->nsyms; i++)
    {
        struct sym *s = &p->syms[i];
        const char *name = p->strings + s->name;
        int64_t distance = llabs(s->value - size / 2);

        if (s->shndx == text && (s->info >> 4) != STB_LOCAL && distance < nearest
            && bsearch(&name, starts, count, sizeof(*starts), by_name))
        {
            best = s;
            nearest = distance;
        }
    }
    free(starts);
    if (best == NULL)
        bad("no place for the jumps of the long branches");
    return best;
}

/* LoadSeg() decides the distance between two sections, so a branch from one to
   another counts as long. */
static int is_far(const struct program *p, const struct rela *r, uint32_t from,
    uint32_t text, int64_t target)
{
    uint32_t to = p->syms[r->sym].shndx;

    if (!IS_BRANCH(r) || (from != text && to != text))
        return 0;
    if (from == to)
        return llabs(target - r->offset) >= REACH - SLACK;
    return to != 0 && to < p->shnum;
}

/* Put a block of jumps in the middle of the largest code section for the long
   branches. A section can have more than one list of relocations: C++ templates
   do that. "total" is the size of all code. */
static void add_jumps(struct program *p, uint32_t text, int64_t total, size_t nfar, const char *object)
{
    uint32_t code = 0, i;
    struct rela *newcode;
    size_t ncode, njumps = 0, n;
    struct jump *jumps = xmalloc(nfar * sizeof(*jumps)), key;
    int64_t *old = xmalloc(p->nsyms * sizeof(*old));
    struct sym *anchor = find_cut(p, text, object);
    int64_t cut = anchor->value, base = (cut + SLOT - 1) & -SLOT, grow, align;
    uint8_t *newtext;

    if (total - cut >= REACH - SLACK || total - p->sh[text].size + cut >= REACH - SLACK)
        bad("a branch is out of reach");

    /* One jump for each target */
    for (i = 1, nfar = 0; i < p->shnum; i++)
    {
        const struct rela *r = (const struct rela *)p->body[i];

        if (p->sh[i].type != SHT_RELA)
            continue;
        if (p->sh[i].info == text)
            code = i;
        for (n = 0; n < p->sh[i].size / sizeof(*r); n++)
        {
            const struct sym *s = &p->syms[r[n].sym];

            key.section = s->shndx;
            key.sym = r[n].sym;
            key.target = s->value + r[n].addend;
            if (is_far(p, &r[n], p->sh[i].info, text, key.target))
                jumps[nfar++] = key;
        }
    }
    qsort(jumps, nfar, sizeof(*jumps), by_target);
    for (n = 0; n < nfar; n++)
        if (!njumps || by_target(&jumps[njumps - 1], &jumps[n]) != 0)
            jumps[njumps++] = jumps[n];

    align = p->sh[text].align > SLOT ? p->sh[text].align : SLOT;
    grow = ((njumps + 1) * SLOT + align - 1) & -align;
#define MOVED(v) ((v) >= cut ? (v) + grow : (v))

    newtext = xmalloc(p->sh[text].size + grow);
    memcpy(newtext, p->body[text], cut);
    memcpy(newtext + cut + grow, p->body[text] + cut, p->sh[text].size - cut);
    for (n = 0; n < (size_t)grow / 4; n++)
        ((uint32_t *)(newtext + cut))[n] = NOP;

    for (n = 0; n < p->nsyms; n++)
    {
        old[n] = p->syms[n].value;
        if (p->syms[n].shndx == text)
            p->syms[n].value = MOVED(old[n]);
    }
    for (i = 1; i < p->shnum; i++)
    {
        struct rela *q = (struct rela *)p->body[i], *end = q + p->sh[i].size / sizeof(*q);

        if (p->sh[i].type != SHT_RELA)
            continue;
        for (; q < end; q++)
        {
            struct sym *s = &p->syms[q->sym];

            key.section = s->shndx;
            key.target = old[q->sym] + q->addend;
            if (is_far(p, q, p->sh[i].info, text, key.target))
            {
                struct jump *j = bsearch(&key, jumps, njumps, sizeof(*jumps), by_target);

                q->sym = anchor - p->syms;
                q->addend = base + (j - jumps) * SLOT - anchor->value;
            }
            else if (s->shndx == text)
                q->addend = MOVED(key.target) - s->value;
            if (p->sh[i].info == text)
                q->offset = MOVED(q->offset);
        }
    }

    /* The jumps' own relocations go to the last list */
    ncode = p->sh[code].size / sizeof(*newcode);
    newcode = xmalloc((ncode + njumps) * sizeof(*newcode));
    memcpy(newcode, p->body[code], ncode * sizeof(*newcode));
    for (n = 0; n < njumps; n++)
    {
        uint32_t *slot = (uint32_t *)(newtext + base + n * SLOT);
        int64_t target = jumps[n].target;

        slot[0] = 0x58000050;           /* ldr x16, .+8 */
        slot[1] = 0xd61f0200;           /* br x16 */
        slot[2] = slot[3] = 0;          /* the target */
        newcode[ncode + n].offset = base + n * SLOT + 8;
        newcode[ncode + n].type = R_AARCH64_ABS64;
        newcode[ncode + n].sym = jumps[n].sym;
        newcode[ncode + n].addend = (jumps[n].section == text ? MOVED(target) : target)
            - p->syms[jumps[n].sym].value;
    }
    p->body[text] = newtext;
    p->sh[text].size += grow;
    p->body[code] = (uint8_t *)newcode;
    p->sh[code].size += njumps * sizeof(*newcode);
    free(jumps);
    free(old);

    if (getenv("COLLECT_AROS_DEBUG") != NULL)
        fprintf(stderr, "[collect-aros] %lu long branches through %lu jumps\n",
            (unsigned long)nfar, (unsigned long)njumps);
}

/* A section is loaded in one piece, so the distances inside it are known. */
static size_t resolve_branches(struct program *p, uint32_t code)
{
    uint32_t text = p->sh[code].info;
    struct rela *r = (struct rela *)p->body[code], *out = r, *end = r + p->sh[code].size / sizeof(*r);
    size_t resolved;

    for (; r < end; r++)
    {
        const struct sym *s = &p->syms[r->sym];
        int64_t distance = s->value + r->addend - r->offset;
        uint32_t *insn = (uint32_t *)(p->body[text] + r->offset);

        if (!IS_BRANCH(r) || s->shndx != text)
        {
            *out++ = *r;
            continue;
        }
        if ((distance & 3) || distance < -REACH || distance >= REACH)
            bad("a branch is out of reach");
        *insn = (*insn & 0xfc000000u) | ((distance >> 2) & 0x03ffffffu);
    }
    resolved = end - out;
    p->sh[code].size -= resolved * sizeof(*r);
    return resolved;
}

/* Section n gets symbol n, the used symbols without a section follow. */
static void drop_symbols(struct program *p)
{
    uint32_t *map = xmalloc(p->nsyms * sizeof(*map)), strtab = p->sh[p->symtab].link, i;
    size_t nkept = p->shnum, nnames = 1, n;
    struct sym *kept;
    char *names;

    memset(map, 0, p->nsyms * sizeof(*map));
    for (i = 1; i < p->shnum; i++)
    {
        struct rela *r = (struct rela *)p->body[i], *end = r + p->sh[i].size / sizeof(*r);

        if (p->sh[i].type == SHT_LLVM_ADDRSIG)
            p->sh[i].size = 0;          /* a list of symbols */
        if (p->sh[i].type == SHT_GROUP)
            p->sh[i].info = 0;          /* its symbol, for another link */
        if (p->sh[i].type != SHT_RELA)
            continue;
        for (; r < end; r++)
        {
            const struct sym *s = &p->syms[r->sym];

            if (s->shndx && s->shndx < p->shnum)
            {
                r->addend += s->value;
                r->sym = s->shndx;
            }
            else if (r->sym)
            {
                if (!map[r->sym])
                {
                    map[r->sym] = nkept++;
                    nnames += strlen(p->strings + s->name) + 1;
                }
                r->sym = map[r->sym];
            }
        }
    }

    kept = xmalloc(nkept * sizeof(*kept));
    memset(kept, 0, nkept * sizeof(*kept));
    names = xmalloc(nnames);
    names[0] = '\0';
    nnames = 1;
    for (i = 1; i < p->shnum; i++)
    {
        kept[i].info = STT_SECTION;
        kept[i].shndx = i;
    }
    for (n = 0; n < p->nsyms; n++)
    {
        struct sym *s = &kept[map[n]];

        if (!map[n])
            continue;
        *s = p->syms[n];
        s->name = nnames;
        if (s->info >> 4 == STB_LOCAL)          /* the local symbols come first */
            s->info |= STB_GLOBAL << 4;
        strcpy(names + nnames, p->strings + p->syms[n].name);
        nnames += strlen(names + nnames) + 1;
    }
    p->body[p->symtab] = (uint8_t *)kept;
    p->sh[p->symtab].size = nkept * sizeof(*kept);
    p->sh[p->symtab].info = p->shnum;
    p->body[strtab] = (uint8_t *)names;
    p->sh[strtab].size = nnames;
    free(map);
}

static void write_program(struct program *p)
{
    FILE *f = fopen(path, "wb");
    uint64_t offset = sizeof(*p->eh), align;
    uint32_t i;

    if (f == NULL)
        bad(strerror(errno));
    put(f, p->eh, sizeof(*p->eh));
#define ALIGN_TO(a) for (align = (a); align > 1 && offset % align; offset++) put(f, "", 1)
    for (i = 1; i < p->shnum; i++)
    {
        ALIGN_TO(p->sh[i].align);
        p->sh[i].offset = offset;
        if (p->sh[i].type == SHT_NOBITS)
            continue;
        put(f, p->body[i], p->sh[i].size);
        offset += p->sh[i].size;
    }
    ALIGN_TO(8);
    p->eh->shoff = offset;
    put(f, p->sh, p->shnum * sizeof(*p->sh));
    rewind(f);
    put(f, p->eh, sizeof(*p->eh));
    if (fclose(f) != 0)
        bad(strerror(errno));
}

void aarch64_finish(const char *file, const char *object, int strip)
{
    struct program p;
    uint8_t *raw;
    uint32_t text = 0, i;
    int64_t total = 0;
    size_t changed = 0;
    off_t size = 0;
    FILE *f = fopen(file, "rb");

    path = file;
    if (f == NULL || fseeko(f, 0, SEEK_END) != 0 || (size = ftello(f)) < (off_t)sizeof(*p.eh))
        bad("cannot read the linker output");
    raw = read_at(f, 0, size);
    fclose(f);

    p.eh = (struct ehdr *)raw;
    p.shnum = p.eh->shnum;
    p.symtab = 0;
    if (!is_program(p.eh) || p.shnum == 0)
    {
        free(raw);
        return;
    }
    p.sh = (struct shdr *)(raw + p.eh->shoff);
    p.body = xmalloc(p.shnum * sizeof(*p.body));
    for (i = 0; i < p.shnum; i++)
    {
        p.body[i] = raw + p.sh[i].offset;
        if (p.sh[i].type == SHT_SYMTAB)
            p.symtab = i;
    }
    if (p.symtab == 0)
    {
        free(p.body);
        free(raw);
        return;
    }
    p.syms = (struct sym *)p.body[p.symtab];
    p.nsyms = p.sh[p.symtab].size / sizeof(*p.syms);
    p.strings = (const char *)p.body[p.sh[p.symtab].link];

    for (i = 1; i < p.shnum; i++)
        if (p.sh[i].flags & SHF_EXECINSTR)
        {
            total += p.sh[i].size;
            if (!text || p.sh[i].size > p.sh[text].size)
                text = i;
        }
    if (total >= REACH - SLACK)
    {
        size_t nfar = 0, n;

        for (i = 1; i < p.shnum; i++)
        {
            const struct rela *r = (const struct rela *)p.body[i];

            if (p.sh[i].type != SHT_RELA)
                continue;
            for (n = 0; n < p.sh[i].size / sizeof(*r); n++)
                nfar += is_far(&p, &r[n], p.sh[i].info, text, p.syms[r[n].sym].value + r[n].addend);
        }
        if (nfar)
            add_jumps(&p, text, total, nfar, object);
    }
    for (i = 1; i < p.shnum; i++)
        if (p.sh[i].type == SHT_RELA && (p.sh[p.sh[i].info].flags & SHF_EXECINSTR))
            changed += resolve_branches(&p, i);
    if (strip)
        drop_symbols(&p);
    if (strip || changed)
        write_program(&p);
    free(p.body);
    free(raw);
}
