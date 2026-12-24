#ifndef RESP_H_
#define RESP_H_

#include <sys/types.h>

#define MAX_ARGS 8

struct command {
    int argc;
    char *argv[MAX_ARGS];
    size_t len[MAX_ARGS];
};

ssize_t parse_command(char *buf, size_t n, struct command *cmd);

#endif