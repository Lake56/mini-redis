#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "resp.h"

#define PORT 6379

struct command cmd;

int main() {
    char *msg = "+PONG\r\n";
    int len = strlen(msg);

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
            
            if(parse > 0) {
                for (int i = 0; i < cmd.argc; i++) {
                    fwrite(cmd.argv[i], 1, cmd.len[i], stdout);
                    printf("\n");
                }

                send(client_fd , msg, len, MSG_NOSIGNAL);
            }
            else if(parse == -1) {
                const char *err = "-ERR protocol error\r\n";
                send(client_fd, err, strlen(err), MSG_NOSIGNAL);
                break;
            }
        }

        close(client_fd);
    }
    

    close(server_fd);

    return 0;
}