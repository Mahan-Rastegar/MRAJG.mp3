#include <pthread.h>
#include "mrajg/event.h"
#include "mrajg_test.h"

static mrajg_evq_t q;
#define N 2000000u

static void *producer(void *arg)
{
    (void)arg;
    for (uint32_t i = 0; i < N;) {
        mrajg_event_t e = {MRAJG_EV_TICK, i};
        if (mrajg_evq_push(&q, e)) i++;
    }
    return 0;
}

int main(void)
{
    mrajg_evq_init(&q);
    mrajg_event_t e;
    CHECK(!mrajg_evq_pop(&q, &e));
    for (uint32_t i = 0; i < MRAJG_EVQ_CAP; i++) { mrajg_event_t x = {1, i}; CHECK(mrajg_evq_push(&q, x)); }
    mrajg_event_t full = {2, 0};
    CHECK(!mrajg_evq_push(&q, full)); /* full -> dropped, not overwritten */
    for (uint32_t i = 0; i < MRAJG_EVQ_CAP; i++) { CHECK(mrajg_evq_pop(&q, &e) && e.arg == i); }
    CHECK(!mrajg_evq_pop(&q, &e));
    /* index wrap-around at 2^32 */
    q.head = q.tail = 0xFFFFFFF0u;
    for (uint32_t i = 0; i < 100; i++) { mrajg_event_t x = {1, i}; CHECK(mrajg_evq_push(&q, x)); CHECK(mrajg_evq_pop(&q, &e) && e.arg == i); }

    /* concurrent SPSC: every value arrives once, in order */
    mrajg_evq_init(&q);
    pthread_t t;
    pthread_create(&t, 0, producer, 0);
    uint32_t next = 0;
    while (next < N) {
        if (mrajg_evq_pop(&q, &e)) { CHECK(e.arg == next); next++; }
    }
    pthread_join(t, 0);
    CHECK(!mrajg_evq_pop(&q, &e));
    TEST_DONE();
}
