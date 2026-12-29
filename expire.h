#ifndef EXPIRE_H_
#define EXPIRE_H_

#include "stdint.h"

#include "hash_table.h"

int64_t now_ms(void);
int is_expired(const struct entry *e);
void expire_sweep(struct hash_table *ht);

#endif