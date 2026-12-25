#include <stdio.h>        // snprintf
#include <string.h>       // strlen, memcpy
#include <strings.h>      // strncasecmp
#include <sys/socket.h>   // send, MSG_NOSIGNAL

#include "command.h"

struct hash_table table;

void send_str(int fd, const char *s) {
    send(fd, s, strlen(s), MSG_NOSIGNAL);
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

void run_command(int fd, const struct command *cmd) {
    if (is_cmd(cmd, "ping") && cmd->argc == 1) {
        send_str(fd, "+PONG\r\n");
    } else if (is_cmd(cmd, "set") && cmd->argc == 3) {
        int rc = ht_set(&table, cmd->argv[1], cmd->len[1],
                        cmd->argv[2], cmd->len[2]);

        send_str(fd, rc == 0 ? "+OK\r\n" : "-ERR out of memory\r\n");
    } else if (is_cmd(cmd, "get") && cmd->argc == 2) {
        struct entry *e = ht_get(&table, cmd->argv[1], cmd->len[1]);

        if (e == NULL) {
            send_str(fd, "$-1\r\n");
        } else {
            reply_value(fd, e);
        }
    } else if (is_cmd(cmd, "del") && cmd->argc == 2) {
        int deleted = ht_del(&table, cmd->argv[1], cmd->len[1]);

        send_str(fd, deleted ? ":1\r\n" : ":0\r\n");
    } else {
        send_str(fd, "-ERR unknown command\r\n");
    }
}