#include "resp.h"

int read_number(const char *buf, size_t n, size_t *pos, long *value) {
    long len = 0;
    size_t start = *pos;

    while(*pos < n && buf[*pos] != '\r') {
        if (buf[*pos] < '0' || buf[*pos] > '9') return -1;

        len = (len * 10) + (buf[*pos] - '0');
        
        if(len > 1024) return -1;

        (*pos)++;
    }

    if(*pos + 2 > n) return 0;

    if(*pos == start || buf[*pos + 1] != '\n') return -1;

    (*pos) = (*pos) + 2;

    *value = len;
    
    return 1;
}

ssize_t parse_command(char *buf, size_t n, struct command *cmd) {
    size_t pos = 0;
    long argc;

    if(n == 0) return 0;

    if(buf[0] != '*') return -1;

    pos++;

    int rc = read_number(buf, n, &pos, &argc);

    if(rc != 1) return rc;

    if(argc < 1 || argc > MAX_ARGS) return -1;

    cmd->argc = argc;

    for(int i = 0; i < cmd->argc; i++) {
        if(pos >= n) return 0;

        if(buf[pos] != '$') return -1;

        pos++;

        long len;
        int rc = read_number(buf, n, &pos, &len);
        if(rc != 1) return rc;
    
        if(len < 0 || len > 1024) return -1;

        if(pos + len + 2 > n) return 0;

        if(buf[pos + len] != '\r' || buf[pos + len + 1] != '\n') return -1;

        cmd->argv[i] = buf + pos;
        cmd->len[i] = len;

        pos += len + 2;
    }
    
    return pos;
}