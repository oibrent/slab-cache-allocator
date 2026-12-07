#include "cachelab.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/*
 * Emit an event line formatted with the event name first, then req and client fields.
 */
void output_event(event_context_t *ev, const char *fmt, ...) {
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    /* Split event name from the rest of the arguments */
    char *space = strchr(buf, ' ');
    if (space != NULL) {
        *space = '\0';
        char *rest = space + 1;
        if (ev != NULL) {
            printf("%s req=%zu client=%d %s\n", buf, ev->req_seq, ev->client_id, rest);
        } else {
            printf("%s %s\n", buf, rest);
        }
    } else {
        if (ev != NULL) {
            printf("%s req=%zu client=%d\n", buf, ev->req_seq, ev->client_id);
        } else {
            printf("%s\n", buf);
        }
    }
}

/*
 * Evict a single victim: remove from index and policy list, report event,
 * update occupancy and evictions count, then free the pool block.
 */
static void evict_one(cache_t *cache, cache_entry_t *victim, event_context_t *ev) {
    if (victim == NULL) {
        return;
    }
    output_event(ev, "EVICT key=%s size=%zu", victim->key, victim->requested_size);
    index_remove(cache, victim);
    policy_remove(cache, victim);
    cache->occupancy -= victim->requested_size;
    cache->evictions++;
    pool_free(&cache->pool, victim->payload, ev);
}

/*
 * Select victim using FIFO: return oldest active insertion (head of policy list).
 */
cache_entry_t *evict_fifo_select(cache_t *cache) {
    // TODO: implement FIFO victim selection
    return cache->policy_head;
}

/*
 * Select victim using Clock: inspect entries starting from clock_hand.
 */
cache_entry_t *evict_clock_select(cache_t *cache) {
    // TODO: implement Clock victim selection
    if (cache->clock_hand == NULL) {
        cache->clock_hand = cache->policy_head;
    }

    while (cache->clock_hand != NULL) {
        if (cache->clock_hand->reference_bit == 1) {
            cache->clock_hand->reference_bit = 0;
            cache->clock_hand = cache->clock_hand->policy_next ? cache->clock_hand->policy_next : cache->policy_head;
        } else {
            cache_entry_t *victim = cache->clock_hand;
            cache->clock_hand = victim->policy_next ? victim->policy_next : cache->policy_head;
            return victim;
        }
    }
    return NULL;
}

/*
 * Handle a GET request.
 */
void handle_get(cache_t *cache, request_t *req, event_context_t *ev) {
    // TODO: implement GET request handling
    cache_entry_t *entry = index_find(cache, req->key);
    if (entry != NULL) {
        cache->hits++;
        entry->reference_bit = 1;
        output_event(ev, "HIT key=%s", req->key);
    } else {
        cache->misses++;
        output_event(ev, "MISS key=%s", req->key);
    }
}

/*
 * Handle a PUT request.
 */
void handle_put(cache_t *cache, request_t *req, event_context_t *ev) {
    // TODO: implement PUT request handling
    output_event(ev, "PUT key=%s size=%zu", req->key, req->size);

    /* Check if requested object exceeds maximum possible payload capacity */
    if (req->size > cache->pool.size - HEADER_SIZE) {
        cache->rejects++;
        output_event(ev, "REJECT key=%s size=%zu", req->key, req->size);
        return;
    }

    /* Check if key already exists (UPDATE) */
    cache_entry_t *existing = index_find(cache, req->key);
    if (existing != NULL) {
        output_event(ev, "UPDATE key=%s old_size=%zu new_size=%zu",
                     existing->key, existing->requested_size, req->size);
        index_remove(cache, existing);
        policy_remove(cache, existing);
        cache->occupancy -= existing->requested_size;
        pool_free(&cache->pool, existing->payload, ev);
    }

    /* Try allocation, evicting if necessary */
    void *p = NULL;
    while ((p = pool_try_alloc(&cache->pool, req->size)) == NULL) {
        cache_entry_t *victim = NULL;
        if (cache->eviction_policy == EVICT_FIFO) {
            victim = evict_fifo_select(cache);
        } else if (cache->eviction_policy == EVICT_CLOCK) {
            victim = evict_clock_select(cache);
        }
        if (victim == NULL) {
            break;
        }
        evict_one(cache, victim, ev);
    }

    if (p == NULL) {
        return;
    }

    /* Fill entry storage and link into index and policy list */
    cache_entry_t *new_entry = &req->entry_storage;
    memset(new_entry->key, 0, sizeof(new_entry->key));
    memcpy(new_entry->key, req->key, sizeof(new_entry->key) - 1);
    new_entry->requested_size = req->size;
    new_entry->payload = p;
    new_entry->reference_bit = 1;
    new_entry->active = 1;

    index_insert(cache, new_entry);
    policy_append(cache, new_entry);
    cache->occupancy += req->size;

    output_event(ev, "ALLOC key=%s size=%zu addr=%zu", req->key, req->size, pool_offset(&cache->pool, p));
}