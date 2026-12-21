/*
 * atomic.c - the atomic library calls for the 68000.
 *
 * The 68000 has no compare-and-swap instruction, so clang calls
 * __sync_* functions for read-modify-write operations on 1, 2 and 4
 * bytes, and the __atomic_* functions for larger objects. An OS-9
 * process has one thread, so plain loads and stores are sufficient.
 * They are not atomic with respect to a signal intercept routine: do
 * not change the same object in the program and in its intercept
 * routine.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/*
 * clang does not let a program define its atomic builtins, so each
 * function has a different C name and gets the library name from an
 * assembler label.
 */
#define LIBCALL(name) __asm__(#name)

void atomic_load(size_t, const void *, void *, int) LIBCALL(__atomic_load);
void atomic_store(size_t, void *, const void *, int)
    LIBCALL(__atomic_store);
void atomic_exchange(size_t, void *, const void *, void *, int)
    LIBCALL(__atomic_exchange);
bool atomic_compare_exchange(size_t, void *, void *, const void *, int, int)
    LIBCALL(__atomic_compare_exchange);
bool atomic_is_lock_free(size_t, const void *)
    LIBCALL(__atomic_is_lock_free);

/* Copies size bytes from src to dst (the generic atomic load). */
void
atomic_load(size_t size, const void *src, void *dst, int order)
{
    (void)order;
    memcpy(dst, src, size);
}

/* Copies size bytes from src to dst (the generic atomic store). */
void
atomic_store(size_t size, void *dst, const void *src, int order)
{
    (void)order;
    memcpy(dst, src, size);
}

/* Copies the old value at ptr to ret, then the value at val to ptr. */
void
atomic_exchange(size_t size, void *ptr, const void *val, void *ret,
                  int order)
{
    (void)order;
    memcpy(ret, ptr, size);
    memcpy(ptr, val, size);
}

/*
 * Compares size bytes at ptr with expected. If they are equal, copies
 * desired to ptr and gives true. If not, copies ptr to expected and
 * gives false.
 */
bool
atomic_compare_exchange(size_t size, void *ptr, void *expected,
                          const void *desired, int success, int failure)
{
    (void)success;
    (void)failure;
    if (memcmp(ptr, expected, size) == 0) {
        memcpy(ptr, desired, size);
        return true;
    }
    memcpy(expected, ptr, size);
    return false;
}

/* Gives false: the generic functions use plain memory operations. */
bool
atomic_is_lock_free(size_t size, const void *ptr)
{
    (void)size;
    (void)ptr;
    return false;
}

/*
 * Declares the function sync_NAME_N with the library name
 * __sync_NAME_N, and starts its definition.
 */
#define SYNC_FN(ret, name, n, args)                                     \
    ret sync_##name##_##n args LIBCALL(__sync_##name##_##n);            \
    ret sync_##name##_##n args

/* Defines __sync_fetch_and_NAME_N: stores expr and gives the old value. */
#define SYNC_RMW(name, n, t, expr)                                      \
    SYNC_FN(t, fetch_and_##name, n, (volatile t *p, t v))               \
    {                                                                   \
        t old = *p;                                                     \
        *p = (t)(expr);                                                 \
        return old;                                                     \
    }

/* Defines __sync_fetch_and_NAME_N: stores v if v cmp old. */
#define SYNC_MINMAX(name, n, t, cmp)                                    \
    SYNC_FN(t, fetch_and_##name, n, (volatile t *p, t v))               \
    {                                                                   \
        t old = *p;                                                     \
        if (v cmp old)                                                  \
            *p = v;                                                     \
        return old;                                                     \
    }

/*
 * Defines all the __sync_* functions for N bytes: t is the signed type
 * and ut the unsigned type.
 */
#define SYNC_SIZE(n, t, ut)                                             \
    SYNC_RMW(add, n, t, old + v)                                        \
    SYNC_RMW(sub, n, t, old - v)                                        \
    SYNC_RMW(and, n, t, old & v)                                        \
    SYNC_RMW(or, n, t, old | v)                                         \
    SYNC_RMW(xor, n, t, old ^ v)                                        \
    SYNC_RMW(nand, n, t, ~(old & v))                                    \
    SYNC_MINMAX(min, n, t, <)                                           \
    SYNC_MINMAX(max, n, t, >)                                           \
    SYNC_MINMAX(umin, n, ut, <)                                         \
    SYNC_MINMAX(umax, n, ut, >)                                         \
    SYNC_FN(t, lock_test_and_set, n, (volatile t *p, t v))              \
    {                                                                   \
        t old = *p;                                                     \
        *p = v;                                                         \
        return old;                                                     \
    }                                                                   \
    SYNC_FN(void, lock_release, n, (volatile t *p))                     \
    {                                                                   \
        *p = 0;                                                         \
    }                                                                   \
    SYNC_FN(t, val_compare_and_swap, n,                                 \
            (volatile t *p, t expected, t desired))                     \
    {                                                                   \
        t old = *p;                                                     \
        if (old == expected)                                            \
            *p = desired;                                               \
        return old;                                                     \
    }                                                                   \
    SYNC_FN(bool, bool_compare_and_swap, n,                             \
            (volatile t *p, t expected, t desired))                     \
    {                                                                   \
        if (*p != expected)                                             \
            return false;                                               \
        *p = desired;                                                   \
        return true;                                                    \
    }

SYNC_SIZE(1, signed char, unsigned char)
SYNC_SIZE(2, short, unsigned short)
SYNC_SIZE(4, int, unsigned int)
