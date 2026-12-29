#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "hash_table.h"

static uint64_t hash_key(const char *key, size_t key_len) {
    uint64_t hash = 14695981039346656037ULL;

    for(size_t i = 0; i < key_len; i++) {
        hash ^= (unsigned char)key[i];
        hash *= 1099511628211ULL;
    }

    return hash;
}

int ht_init(struct hash_table *ht, size_t n_slots) {
    ht->slots = calloc(n_slots, sizeof *ht->slots);

    if(ht->slots == NULL) return -1;

    ht->mask = n_slots - 1;
    ht->size = 0;

    return 0;
}

struct entry *ht_get(struct hash_table *ht, const char *key, size_t key_len) {
    size_t slot = hash_key(key, key_len) & ht->mask;

    for (struct entry *e = ht->slots[slot]; e != NULL; e = e->next) {
        if (e->key_len == key_len && memcmp(e->key, key, key_len) == 0) {
            return e;  
        }
    }

    return NULL;
}

static char *copy_bytes(const char *src, size_t len) {
    char *copy = malloc(len + 1);

    if (copy == NULL) {
        return NULL;
    }

    memcpy(copy, src, len);

    copy[len] = '\0';

    return copy;
}

int ht_set(struct hash_table *ht, const char *key, size_t key_len, const char *val, size_t val_len) {
    struct entry *e = ht_get(ht, key, key_len);

    if (e != NULL) {
        char *new_val = copy_bytes(val, val_len);
     
        if (new_val == NULL) {
            return -1;
        }
     
        free(e->val);
        
        e->val = new_val;
        e->val_len = val_len;
        e->expire_at = 0;
     
        return 0;
    }

    e = malloc(sizeof *e);                 
    if (e == NULL) {
        return -1;
    }

    e->key = copy_bytes(key, key_len);
    e->val = copy_bytes(val, val_len);

    if (e->key == NULL || e->val == NULL) {
        free(e->key);                      
        free(e->val);
        free(e);
        return -1;
    
    }

    e->key_len = key_len;
    e->val_len = val_len;
    e->expire_at = 0;
    
    size_t slot = hash_key(key, key_len) & ht->mask;
    e->next = ht->slots[slot];
    ht->slots[slot] = e;
    ht->size++;
    
    return 0;
}

int ht_del(struct hash_table *ht, const char *key, size_t key_len) {
    size_t slot = hash_key(key, key_len) & ht->mask;
    struct entry *prev = NULL;
    struct entry *e = ht->slots[slot];

    while(e != NULL) {
        if(e->key_len == key_len && memcmp(e->key, key, key_len) == 0) {
            if(prev == NULL) {
                ht->slots[slot] = e->next;
            }
            else {
                prev->next = e->next;
            }

            free(e->key);
            free(e->val);
            free(e);

            ht->size--;

            return 1;
        }

        prev = e;
        e = e->next;
    }

    return 0;
}

void ht_free(struct hash_table *ht) {
    for(size_t i = 0; i <= ht->mask; i++) {
        struct entry *e = ht->slots[i];

        while(e != NULL) {
            struct entry *next = e->next;

            free(e->key);
            free(e->val);
            free(e);

            e = next;
        }
    }

    free(ht->slots);

    ht->slots = NULL;
    ht->size = 0;
}