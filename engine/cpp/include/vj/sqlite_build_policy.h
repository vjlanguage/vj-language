#ifndef VJ_SQLITE_BUILD_POLICY_H
#define VJ_SQLITE_BUILD_POLICY_H

/* AArch64 glibc provides an optimized memset implementation. Keep SQLite's
 * page initialization on that implementation instead of the scalar compiler
 * runtime fallback linked into the VJ executable. */
#if defined(VJ_SQLITE_USE_GLIBC_MEMSET)
extern void *vj_sqlite_glibc_memset(void *, int, __SIZE_TYPE__);
__asm__(".symver vj_sqlite_glibc_memset,memset@GLIBC_2.17");
#define memset vj_sqlite_glibc_memset
#endif

/* Shared dependency default for ordinary products and component builds.
 * Global SQLite allocation counters are optional; connection/statement
 * accounting and product resource budgets remain independent. */
#if defined(SQLITE_DEFAULT_MEMSTATUS) && SQLITE_DEFAULT_MEMSTATUS != 0
#error "VJ SQLite builds require SQLITE_DEFAULT_MEMSTATUS=0"
#endif
#ifndef SQLITE_DEFAULT_MEMSTATUS
#define SQLITE_DEFAULT_MEMSTATUS 0
#endif

#endif
