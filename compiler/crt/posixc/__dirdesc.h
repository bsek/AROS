#ifndef __DIRDESC_H
#define __DIRDESC_H

#include <dirent.h>
#include <dos/exall.h>

#include <aros/types/off_t.h>

struct __dirdesc
{
   int                  fd;
   void                 *priv;
   struct dirent        ent;
   struct dirent64      ent64;
   off_t                pos;
   /* entries are fetched in batches with ExAll() */
   struct ExAllControl  *eac;   /* NULL until the first batch */
   struct ExAllData     *ead;   /* next unread entry in buf */
   APTR                 buf;
   BOOL                 more;   /* ExAll() has entries beyond buf */
};

/* Next entry, or NULL with IoErr() set */
struct ExAllData *__dir_next(DIR *dir, BPTR lock);
/* Ends a pending scan; the next __dir_next() starts over */
void __dir_reset(DIR *dir, BPTR lock);

#endif /* __DIRDESC_H */
