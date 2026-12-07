# Custom Memory Pool & Eviction Cache (pool.c & cache.c)

A C11 embedded free-list heap allocator supporting first-fit and best-fit placement, aligned block splitting, and bidirectional boundary coalescing paired with FIFO and Clock (Second-Chance) cache eviction policies.

## System Boundary & Attribution
- Implemented (pool.c & cache.c): first_fit, best_fit, split_if_possible, pool_try_alloc, pool_free (forward and backward coalescing), evict_fifo_select, evict_clock_select, handle_get, and handle_put.
- Provided Scaffold: Pool initialization/inspection helpers, hash index, and trace replay harness (cachelab.h) provided as part of CSC 139 (Operating Systems) at CSU Sacramento.

## Build & Run
```bash
gcc -std=c11 -Wall -Wextra -O2 pool.c cache.c -o cachelab
```
