#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "resp.h"
#include "hash_table.h"

#define PORT 6379

struct command cmd;
struct hash_table table;

static void send_str(int fd, const char *s) {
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

static void run_command(int fd, const struct command *cmd) {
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

int main() {
    // create the listening TCP socket (IPv4)
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if(server_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    // allow restarting without waiting for the port to be freed
    int yes = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    // accept local connections only, on the Redis port
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);


    // attach the socket to that address (bind)
    int server_bind = bind(server_fd, (struct sockaddr *)&addr, sizeof addr);

    if(server_bind == -1) {
        perror("bind");
        return EXIT_FAILURE;
    }

    // start queueing incoming connections (listen)
    int server_listen = listen(server_fd, SOMAXCONN);

    if(server_listen == -1) {
        perror("listen");
        return EXIT_FAILURE;
    }

    if(ht_init(&table, 1024) != 0) {
        perror("ht_init");
        return 1;
    }

    while(1) {
        // wait for a client (accept)
        int client_fd = accept(server_fd, NULL, NULL);
    
        if(client_fd == -1) {
            perror("accept");
            continue;
        }
        // read its request (recv)
        char buffer[1024];
        ssize_t n;
        while((n = recv(client_fd, buffer, sizeof buffer, 0)) > 0) {
            ssize_t parse = parse_command(buffer, n, &cmd);
            
            if (parse > 0) {
                run_command(client_fd, &cmd);
            } else if (parse == -1) {
                send_str(client_fd, "-ERR protocol error\r\n");
             
                break;
            }
        }

        close(client_fd);
    }
    

    close(server_fd);

    return 0;
}