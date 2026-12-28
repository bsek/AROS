#ifndef _AARCH64_H_
#define _AARCH64_H_

/*
 * Work on a finished AArch64 program that the linker leaves to the loader:
 * resolves the branches inside a section, and leads those that reach further
 * than 128 MB through a jump. 'object' is the relocatable object the program
 * was linked from. With 'strip', only the undefined symbols are kept.
 */
extern void aarch64_finish(const char *file, const char *object, int strip);

#endif /* !_AARCH64_H_ */
