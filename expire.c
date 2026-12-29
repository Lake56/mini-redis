#include <time.h>

#include "expire.h"

int64_t now_ms(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (ts.tv_sec * 1000) + (ts.tv_nsec / 1000000);
}

int is_expired(const struct entry *e) {
    if(e->expire_at == 0) return 0;

    return e->expire_at <= now_ms();
}

void expire_sweep(struct hash_table *ht) {
    for (size_t i = 0; i <= ht->mask; i++) {
        struct entry *e = ht->slots[i];

        while (e != NULL) {
            struct entry *next = e->next;   
            if (is_expired(e)) {
                ht_del(ht, e->key, e->key_len);
            }
            
            e = next;
        }
    }
}