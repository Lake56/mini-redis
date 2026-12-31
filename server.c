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
#include "command.h"
#include "event_loop.h"
#include "aof.h"

#define AOF_PATH "appendonly.aof"

#define PORT 6379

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

    if (aof_load(AOF_PATH) != 0) {
        fprintf(stderr, "cannot load %s\n", AOF_PATH);

        return 1;
    }

    if (aof_open(AOF_PATH) != 0) {
        perror("aof_open");

        return 1;
    }

    event_loop(server_fd);

    aof_sync();
    
    ht_free(&table);

    close(server_fd);

    return 0;
}