#include <stdio.h>        
#include <stdlib.h>
#include <string.h>       
#include <strings.h>      
#include <sys/socket.h>   

#include "command.h"
#include "expire.h"

struct hash_table table;

void send_str(int fd, const char *s) {
    send(fd, s, strlen(s), MSG_NOSIGNAL);
} 

static struct entry *lookup(const char *key, size_t len) {
    struct entry *e = ht_get(&table, key, len);

    if(e != NULL && is_expired(e)) {
        ht_del(&table, key, len);

        return NULL;
    }

    return e;
}

static int is_cmd(const struct command *cmd, const char *name) {
    return cmd->len[0] == strlen(name) && strncasecmp(cmd->argv[0], name, cmd->len[0]) == 0;
}

static void reply_value(int fd, const struct entry *e) {
    char reply[1100];
    int n = snprintf(reply, sizeof reply, "$%zu\r\n", e->val_len);

    memcpy(reply + n, e->val, e->val_len);
    memcpy(reply + n + e->val_len, "\r\n", 2);

    send(fd, reply, n + e->val_len + 2, MSG_NOSIGNAL);
}

static int parse_seconds(const char *s, size_t len, long *out) {
    char num[16];
    char *end;

    if (len == 0 || len >= sizeof num) {
        return -1;
    }

    memcpy(num, s, len);
    num[len] = '\0';

    *out = strtol(num, &end, 10);

    return *end == '\0' ? 0 : -1;
}

static void set_command(int fd, const struct command *cmd) {
    long seconds = 0;

    if (cmd->argc == 5) {
        if (cmd->len[3] != 2 || strncasecmp(cmd->argv[3], "ex", 2) != 0) {
            send_str(fd, "-ERR syntax error\r\n");

            return;
        }
        if (parse_seconds(cmd->argv[4], cmd->len[4], &seconds) != 0 || seconds <= 0) {
            send_str(fd, "-ERR invalid expire time\r\n");

            return;
        }
    }

    if (ht_set(&table, cmd->argv[1], cmd->len[1], cmd->argv[2], cmd->len[2]) != 0) {
        send_str(fd, "-ERR out of memory\r\n");

        return;
    }
    if (seconds > 0) {
        struct entry *e = ht_get(&table, cmd->argv[1], cmd->len[1]);

        e->expire_at = now_ms() + (int64_t)seconds * 1000;
    }

    send_str(fd, "+OK\r\n");
}

void run_command(int fd, const struct command *cmd) {
    if (is_cmd(cmd, "ping") && cmd->argc == 1) {
        send_str(fd, "+PONG\r\n");
    }
    else if (is_cmd(cmd, "set") && (cmd->argc == 3 || cmd->argc == 5)) {
        set_command(fd, cmd);
    }
    else if (is_cmd(cmd, "get") && cmd->argc == 2) {
        struct entry *e = lookup(cmd->argv[1], cmd->len[1]);

        if (e == NULL) {
            send_str(fd, "$-1\r\n");
        } else {
            reply_value(fd, e);
        }
    }
    else if (is_cmd(cmd, "del") && cmd->argc == 2) {
        lookup(cmd->argv[1], cmd->len[1]);

        int deleted = ht_del(&table, cmd->argv[1], cmd->len[1]);

        send_str(fd, deleted ? ":1\r\n" : ":0\r\n");
    }
    else if(is_cmd(cmd, "expire") && cmd->argc == 3) {
        char num[16];
        char *end;

        if (cmd->len[2] == 0 || cmd->len[2] >= sizeof num) {
            send_str(fd, "-ERR value is not an integer\r\n");
        
            return;
        }

        memcpy(num, cmd->argv[2], cmd->len[2]);
        num[cmd->len[2]] = '\0';

        long seconds = strtol(num, &end, 10);
        if (*end != '\0') {
            send_str(fd, "-ERR value is not an integer\r\n");
        
            return;
        }

        struct entry *e = lookup(cmd->argv[1], cmd->len[1]);
        if (e == NULL) {
            send_str(fd, ":0\r\n");
        } else {
            e->expire_at = now_ms() + (int64_t)seconds * 1000;
        
            send_str(fd, ":1\r\n");
        }
    }
    else if (is_cmd(cmd, "ttl") && cmd->argc == 2) {
        struct entry *e = lookup(cmd->argv[1], cmd->len[1]);

        if (e == NULL) {
            send_str(fd, ":-2\r\n");
        } else if (e->expire_at == 0) {
            send_str(fd, ":-1\r\n");
        } else {
            char reply[32];
            long long left = (e->expire_at - now_ms() + 500) / 1000;

            snprintf(reply, sizeof reply, ":%lld\r\n", left);
            send_str(fd, reply);
        }
    }
    else {
        send_str(fd, "-ERR unknown command\r\n");
    }
}