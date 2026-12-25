#ifndef COMMAND_H_
#define COMMAND_H_

#include "resp.h"
#include "hash_table.h"

extern struct hash_table table;  

void send_str(int fd, const char *s);
void run_command(int fd, const struct command *cmd);

#endif