#ifndef AOF_H_
#define AOF_H_

#include "resp.h"

int aof_open(const char *path);
void aof_append(const struct command *cmd);
void aof_sync(void);
int aof_load(const char *path);

#endif