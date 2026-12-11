/*
 * solver.c - Identify the geometry, replacement policy and store behavior
 * of a cache using only the probe interface.
 */
#include "solver.h"

/* A second pass consisting entirely of hits leaves all loaded blocks intact. */
static int all_fit(int count, uint32_t stride)
{
    cache_flush();
    for (int i = 0; i < count; ++i)
        cache_load(i * stride);
    for (int i = 0; i < count; ++i) {
        if (!cache_load(i * stride))
            return 0;
    }
    return 1;
}

static int replacement_policy(int ways, uint32_t stride)
{
    if (ways == 1)
        return POLICY_LRU;  /* All policies evict the only line. */

    int previous = POLICY_RANDOM;
    for (int trial = 0; trial < 64; ++trial) {
        cache_flush();
        for (int i = 0; i < ways; ++i)
            cache_load(i * stride);
        cache_load(0);              /* FIFO's oldest is 0, LRU's is 1. */
        cache_load(ways * stride);  /* Force exactly one eviction. */

        int observed;
        if (!cache_load(0))
            observed = POLICY_FIFO;
        else if (!cache_load(stride))
            observed = POLICY_LRU;
        else
            return POLICY_RANDOM;   /* Both predicted victims survived. */
        if (trial > 0 && observed != previous)
            return POLICY_RANDOM;
        previous = observed;
    }
    return previous;
}

void solve(void)
{
    int b = 0;

    /* Load block 0. The first power-of-two offset that misses is its size. */
    cache_flush();
    cache_load(0);
    while (cache_load(1u << b))
        ++b;

    /* At most nine set bits: all multiples of this stride share set zero. */
    uint32_t same_set = 1u << (b + 9);
    int ways = 1;
    while (all_fit(ways + 1, same_set))
        ++ways;

    int s = 0;
    while (all_fit(ways + 1, 1u << (b + s)))
        ++s;

    cache_flush();
    cache_store(0);
    int write_allocate = cache_load(0);
    int policy = replacement_policy(ways, same_set);
    report(b, s, ways, policy, write_allocate);
}
