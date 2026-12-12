/*
 *
 * TODO: Have to put all of these data structures in one repo
 *
 * my_queue.h - generic FIFO queue (growable ring buffer) for C, built with macros.
 *
 * Usage:
 *     QUEUE_DEFINE(int, IntQueue)     (no trailing semicolon)
 *
 *     IntQueue q;
 *     IntQueue_init(&q);
 *     IntQueue_push(&q, 42);
 *     int x;
 *     IntQueue_pop(&q, &x);
 *     IntQueue_deinit(&q);
 *
 * Notes:
 *     - Functions that can allocate return false when memory runs out or a
 *       size computation would overflow. The queue is left unchanged then.
 *     - T can be any type you can write before a '*'. Function pointer and
 *       array types need a typedef first.
 *     - Index 0 is the front (oldest element), len - 1 is the back.
 *     - Elements may wrap around the end of data, so do not index data
 *       directly. Use Name_at or Name_get.
 *     - push, reserve and shrink_to_fit may move the buffer, which invalidates
 *       pointers from Name_at, Name_front and Name_back.
 *     - The queue never frees what the elements point to.
 *     - Allocator: define both QUEUE_REALLOC and QUEUE_FREE, or neither.
 *     - Requires C99 or later.
 */

#ifndef MY_QUEUE_H
#define MY_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(QUEUE_REALLOC) != defined(QUEUE_FREE)
#error "Define both QUEUE_REALLOC and QUEUE_FREE, or neither."
#endif

#ifndef QUEUE_REALLOC
#define QUEUE_REALLOC realloc
#define QUEUE_FREE free
#endif

#ifndef QUEUE_ASSERT
#include <assert.h>
#define QUEUE_ASSERT(cond) assert(cond)
#endif

/* Capacity allocated the first time a queue grows from empty. */
#ifndef QUEUE_INITIAL_CAP
#define QUEUE_INITIAL_CAP 8
#endif

#define QUEUE_DEFINE(T, Name)                                                      \
    typedef struct Name {                                                          \
        T *data; /* heap buffer, used as a ring */                                 \
        size_t head; /* position of the front element in data */                   \
        size_t len; /* number of elements currently stored */                      \
        size_t cap; /* number of elements the buffer can hold */                   \
    } Name;                                                                        \
                                                                                   \
    /* Initialize q as an empty queue. Does not allocate. */                       \
    static inline void Name##_init(Name *q)                                        \
    {                                                                              \
        q->data = NULL;                                                            \
        q->head = 0;                                                               \
        q->len = 0;                                                                \
        q->cap = 0;                                                                \
    }                                                                              \
                                                                                   \
    /* Free the buffer and reset q. Safe to call twice. */                         \
    static inline void Name##_deinit(Name *q)                                      \
    {                                                                              \
        QUEUE_FREE(q->data);                                                       \
        Name##_init(q);                                                            \
    }                                                                              \
                                                                                   \
    static inline size_t Name##_len(const Name *q)                                 \
    {                                                                              \
        return q->len;                                                             \
    }                                                                              \
                                                                                   \
    /* Position in data of logical index i. Internal; requires i < cap. */         \
    static inline size_t Name##_slot(const Name *q, size_t i)                      \
    {                                                                              \
        size_t until_end = q->cap - q->head;                                       \
        return i < until_end ? q->head + i : i - until_end;                        \
    }                                                                              \
                                                                                   \
    /*                                                                           \
     * Internal: move the elements to a new buffer of cap slots, unwrapped so    \
     * that the front is at position 0. Requires cap >= len and cap > 0.         \
     */ \
    static inline bool Name##_relocate(Name *q, size_t cap)                        \
    {                                                                              \
        if (cap > SIZE_MAX / sizeof(T)) {                                          \
            return false;                                                          \
        }                                                                          \
                                                                                   \
        T *p = QUEUE_REALLOC(NULL, cap * sizeof(T));                               \
        if (p == NULL) {                                                           \
            return false;                                                          \
        }                                                                          \
                                                                                   \
        if (q->len > 0) {                                                          \
            size_t first = q->cap - q->head;                                       \
            if (first > q->len) {                                                  \
                first = q->len;                                                    \
            }                                                                      \
            memcpy(p, &q->data[q->head], first * sizeof(T));                       \
            memcpy(&p[first], q->data, (q->len - first) * sizeof(T));              \
        }                                                                          \
                                                                                   \
        QUEUE_FREE(q->data);                                                       \
        q->data = p;                                                               \
        q->head = 0;                                                               \
        q->cap = cap;                                                              \
                                                                                   \
        return true;                                                               \
    }                                                                              \
                                                                                   \
    /* Make room for at least want elements. Capacity doubles on growth. */        \
    static inline bool Name##_reserve(Name *q, size_t want)                        \
    {                                                                              \
        if (want <= q->cap) {                                                      \
            return true;                                                           \
        }                                                                          \
                                                                                   \
        size_t cap = q->cap ? q->cap : QUEUE_INITIAL_CAP;                          \
                                                                                   \
        while (cap < want) {                                                       \
            if (cap > SIZE_MAX / 2) {                                              \
                return false;                                                      \
            }                                                                      \
            cap *= 2;                                                              \
        }                                                                          \
                                                                                   \
        return Name##_relocate(q, cap);                                            \
    }                                                                              \
                                                                                   \
    /* Release unused capacity so that cap == len. */                              \
    static inline bool Name##_shrink_to_fit(Name *q)                               \
    {                                                                              \
        if (q->len == q->cap) {                                                    \
            return true;                                                           \
        }                                                                          \
                                                                                   \
        if (q->len == 0) {                                                         \
            Name##_deinit(q);                                                      \
            return true;                                                           \
        }                                                                          \
                                                                                   \
        return Name##_relocate(q, q->len);                                         \
    }                                                                              \
                                                                                   \
    /* Append item at the back. Returns false if memory ran out. */                \
    static inline bool Name##_push(Name *q, T item)                                \
    {                                                                              \
        if (!Name##_reserve(q, q->len + 1)) {                                      \
            return false;                                                          \
        }                                                                          \
                                                                                   \
        q->data[Name##_slot(q, q->len)] = item;                                    \
        q->len++;                                                                  \
                                                                                   \
        return true;                                                               \
    }                                                                              \
                                                                                   \
    /*                                                                           \
     * Remove the front element, storing it in out if out is not NULL.           \
     * Returns false if the queue is empty.                                      \
     */ \
    static inline bool Name##_pop(Name *q, T *out)                                 \
    {                                                                              \
        if (q->len == 0) {                                                         \
            return false;                                                          \
        }                                                                          \
                                                                                   \
        if (out != NULL) {                                                         \
            *out = q->data[q->head];                                               \
        }                                                                          \
                                                                                   \
        q->head = Name##_slot(q, 1 % q->cap);                                      \
        q->len--;                                                                  \
                                                                                   \
        return true;                                                               \
    }                                                                              \
                                                                                   \
    /* Pointer to element i counted from the front, or NULL if out of bounds. */   \
    static inline T *Name##_at(Name *q, size_t i)                                  \
    {                                                                              \
        return i < q->len ? &q->data[Name##_slot(q, i)] : NULL;                    \
    }                                                                              \
                                                                                   \
    /* Element i by value. Asserts that i is in bounds. */                         \
    static inline T Name##_get(const Name *q, size_t i)                            \
    {                                                                              \
        QUEUE_ASSERT(i < q->len);                                                  \
                                                                                   \
        return q->data[Name##_slot(q, i)];                                         \
    }                                                                              \
                                                                                   \
    /* Pointer to the oldest element, or NULL if empty. */                         \
    static inline T *Name##_front(Name *q)                                         \
    {                                                                              \
        return Name##_at(q, 0);                                                    \
    }                                                                              \
                                                                                   \
    /* Pointer to the newest element, or NULL if empty. */                         \
    static inline T *Name##_back(Name *q)                                          \
    {                                                                              \
        return q->len ? Name##_at(q, q->len - 1) : NULL;                           \
    }                                                                              \
                                                                                   \
    /* Remove all elements but keep the buffer for reuse. */                       \
    static inline void Name##_clear(Name *q)                                       \
    {                                                                              \
        q->head = 0;                                                               \
        q->len = 0;                                                                \
    }                                                                              \
                                                                                   \
    /* Checks if a queue contains any items */                                     \
    static inline bool Name##_is_empty(Name *q)                                    \
    {                                                                              \
        return q->len == 0;                                                        \
    }

#endif
