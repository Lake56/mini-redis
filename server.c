#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#define PORT 6379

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

    // always reply PONG (no parsing yet)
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

    // wait for a client (accept)
    int client_fd = accept(server_fd, NULL, NULL);

    if(client_fd == -1) {
        perror("accept");
        return EXIT_FAILURE;
    }
    
    // read its request (recv)
    char buffer[1024];
    ssize_t n = recv(client_fd, buffer, sizeof buffer, 0);

    if(n == - 1) {
        perror("recv");
    }
    else if(n == 0) {
        printf("Client closed the connection\n");
    }
    else {
        fwrite(buffer, 1, (size_t)n, stdout);
    }

    // always reply PONG (send)
    send(client_fd  , msg, len, 0);

    close(client_fd);
    close(server_fd);

    return 0;
}