#ifndef HASH_TABLE_H_
#define HASH_TABLE_H_

#include <stddef.h>

struct entry {
    struct entry *next;
    char *key;
    size_t key_len;
    char *val;
    size_t val_len;
    int64_t expire_at;
};

struct hash_table {
    struct entry **slots;
    size_t mask;
    size_t size;
};

int ht_init(struct hash_table *ht, size_t n_slots);
int ht_set(struct hash_table *ht, const char *key, size_t key_len, const char *val, size_t val_len);
struct entry *ht_get(struct hash_table *ht, const char *key, size_t key_len);
int ht_del(struct hash_table *ht, const char *key, size_t key_len);
void ht_free(struct hash_table *ht);

#endif