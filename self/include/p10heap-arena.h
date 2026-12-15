#ifndef PDP10_HEAP_ARENA_H
#define PDP10_HEAP_ARENA_H
#include <stddef.h>
/* Arena must be aligned for long double and pointer storage.
 * Reinitializing invalidates all existing allocations.
 * This allocator is not thread-safe. */
void p10heap_init(void *arena, size_t bytes);
#endif
