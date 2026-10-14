#ifndef VJ_SQLITE_BUILD_POLICY_H
#define VJ_SQLITE_BUILD_POLICY_H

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
