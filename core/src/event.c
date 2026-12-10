#include "mrajg/event.h"

/*
 * Lock-free single-producer / single-consumer ring buffer. Indices grow
 * monotonically and wrap naturally at 2^32; capacity is a power of two so
 * (index & (CAP-1)) is the slot. Safe on a single core with ISR producers that
 * do not preempt each other. On SMP targets use acquire/release atomics.
 */
#if defined(__GNUC__)
#define MRAJG_BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#else
#define MRAJG_BARRIER() ((void)0)
#endif

void mrajg_evq_init(mrajg_evq_t *q)
{
    q->head = 0u;
    q->tail = 0u;
}

bool mrajg_evq_push(mrajg_evq_t *q, mrajg_event_t ev)
{
    uint32_t h = q->head;
    if ((uint32_t)(h - q->tail) >= MRAJG_EVQ_CAP) {
        return false;
    }
    q->buf[h & (MRAJG_EVQ_CAP - 1u)] = ev;
    MRAJG_BARRIER();
    q->head = h + 1u;
    return true;
}

bool mrajg_evq_pop(mrajg_evq_t *q, mrajg_event_t *ev)
{
    uint32_t t = q->tail;
    if (t == q->head) {
        return false;
    }
    MRAJG_BARRIER();
    *ev = q->buf[t & (MRAJG_EVQ_CAP - 1u)];
    MRAJG_BARRIER();
    q->tail = t + 1u;
    return true;
}
