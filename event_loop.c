#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "signal.h"

#include "command.h"
#include "event_loop.h"
#include "expire.h"
#include "aof.h"

#define MAX_CLIENTS 64
#define BUF_SIZE 4096

struct client {
    char buf[BUF_SIZE];
    size_t used;   
};

static struct pollfd fds[MAX_CLIENTS + 1];       
static struct client clients[MAX_CLIENTS + 1];
static int nfds = 1;

static volatile sig_atomic_t stop = 0;

static void handle_sigint(int sig) {
    (void)sig;
    stop = 1;
}

static void add_client(int server_fd) {
    int fd = accept(server_fd, NULL, NULL);
    if (fd == -1) {
        perror("accept");
        return;
    }

    if (nfds == MAX_CLIENTS + 1) {   
        close(fd);
        return;
    }

    int yes = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof yes);

    fds[nfds] = (struct pollfd){ .fd = fd, .events = POLLIN };
    clients[nfds].used = 0;
    nfds++;
}

static void remove_client(int i) {
    close(fds[i].fd);

    nfds--;
    fds[i] = fds[nfds];
    clients[i] = clients[nfds];
}

static int read_client(int fd, struct client *c) {
    ssize_t n = recv(fd, c->buf + c->used, BUF_SIZE - c->used, 0);
    if (n <= 0) {
        return -1;
    }

    c->used += n;

    struct command cmd;
    size_t done = 0;    

    while (done < c->used) {
        ssize_t parsed = parse_command(c->buf + done, c->used - done, &cmd);
        if (parsed == 0) {
            break;     
        }

        if (parsed < 0) {
            send_str(fd, "-ERR protocol error\r\n");
            return -1;
        }

        run_command(fd, &cmd);
        done += parsed;
    }

    memmove(c->buf, c->buf + done, c->used - done);
    c->used -= done;

    if (c->used == BUF_SIZE) {
        send_str(fd, "-ERR command too long\r\n");
        return -1;
    }

    return 0;
}

int event_loop(int server_fd) {
    fds[0] = (struct pollfd){ .fd = server_fd, .events = POLLIN };
    int64_t last_sweep = now_ms();
    int64_t last_sync = now_ms();

    signal(SIGINT, handle_sigint);   

    while (!stop) {                  
        if (poll(fds, nfds, 100) == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("poll");
            return -1;
        }

        if (now_ms() - last_sweep >= 100) {
            expire_sweep(&table);
            last_sweep = now_ms();
        }

        if (now_ms() - last_sync >= 1000) {
            aof_sync();
            last_sync = now_ms();
        }

        for (int i = nfds - 1; i >= 1; i--) {
            if (fds[i].revents & (POLLIN | POLLERR | POLLHUP)) {
                if (read_client(fds[i].fd, &clients[i]) == -1) {
                    remove_client(i);
                }
            }
        }

        if (fds[0].revents & POLLIN) {
            add_client(server_fd);
        }
    }

    for (int i = 1; i < nfds; i++) {
        close(fds[i].fd);
    }

    return 0;
}