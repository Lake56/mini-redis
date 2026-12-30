#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define PORT 6379

static int failed = 0;

static int connect_server(void) {
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd == -1) {
        perror("socket");

        return -1;
    }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(sock_fd, (struct sockaddr *)&addr, sizeof addr) == -1) {
        perror("connect");
        close(sock_fd);

        return -1;
    }

    return sock_fd;
}

static void check(int fd, const char *name, const char *request, const char *expected) {
    char reply[4096];
    size_t want = strlen(expected);
    size_t got = 0;

    struct timeval timeout = { .tv_sec = 1 };

    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);

    send(fd, request, strlen(request), MSG_NOSIGNAL);

    while (got < want) {
        ssize_t n = recv(fd, reply + got, want - got, 0);
        if (n <= 0) {
            break;
        }

        got += n;
    }

    if (got == want && memcmp(reply, expected, want) == 0) {
        printf("OK    %s\n", name);
    } else {
        printf("FAIL  %s: got %.*s\n", name, (int)got, reply);

        failed++;
    }
}

static void check_cmd(int fd, const char *text, const char *expected) {
    char copy[256];
    char request[512];
    char *argv[8];
    int argc = 0;

    snprintf(copy, sizeof copy, "%s", text);

    for (char *w = strtok(copy, " "); w != NULL && argc < 8; w = strtok(NULL, " ")) {
        argv[argc++] = w;
    }

    int len = snprintf(request, sizeof request, "*%d\r\n", argc);
    for (int i = 0; i < argc; i++) {
        len += snprintf(request + len, sizeof request - len, "$%zu\r\n%s\r\n",
                        strlen(argv[i]), argv[i]);
    }

    check(fd, text, request, expected);
}

static void check_bad(const char *name, const char *request) {
    int fd = connect_server();
    if (fd == -1) {
        failed++;
        return;
    }

    check(fd, name, request, "-ERR protocol error\r\n");

    close(fd);
}

static void test_commands(int fd) {
    check_cmd(fd, "ping", "+PONG\r\n");
    check_cmd(fd, "PING", "+PONG\r\n");
    check_cmd(fd, "set a 1", "+OK\r\n");
    check_cmd(fd, "get a", "$1\r\n1\r\n");
    check_cmd(fd, "set a hello", "+OK\r\n");
    check_cmd(fd, "get a", "$5\r\nhello\r\n");
    check_cmd(fd, "del a", ":1\r\n");
    check_cmd(fd, "del a", ":0\r\n");
    check_cmd(fd, "get a", "$-1\r\n");
}

static void test_expiry(int fd) {
    check_cmd(fd, "ttl nokey", ":-2\r\n");
    check_cmd(fd, "expire nokey 10", ":0\r\n");
    check_cmd(fd, "set b 1", "+OK\r\n");
    check_cmd(fd, "ttl b", ":-1\r\n");
    check_cmd(fd, "expire b 100", ":1\r\n");
    check_cmd(fd, "ttl b", ":100\r\n");
    check_cmd(fd, "set c 1 EX 1", "+OK\r\n");
    check_cmd(fd, "get c", "$1\r\n1\r\n");
    sleep(2);
    check_cmd(fd, "get c", "$-1\r\n");
}

static void test_errors(int fd) {
    check_cmd(fd, "hola", "-ERR unknown command\r\n");
    check_cmd(fd, "get a b", "-ERR unknown command\r\n");
    check_cmd(fd, "expire b abc", "-ERR value is not an integer\r\n");
    check_cmd(fd, "set d 1 EX 0", "-ERR invalid expire time\r\n");
    check_cmd(fd, "set d 1 XX 5", "-ERR syntax error\r\n");

    check_bad("not RESP", "hola\r\n");
    check_bad("bad terminator", "*1\r\n$4\r\npingXX");
    check_bad("huge number", "*1\r\n$99999999999999999999\r\n");
}

static void test_network(int fd) {
    send(fd, "*1\r\n$4\r\npi", 10, MSG_NOSIGNAL);

    usleep(50000);

    check(fd, "split command", "ng\r\n", "+PONG\r\n");

    check(fd, "two commands", "*1\r\n$4\r\nping\r\n*1\r\n$4\r\nping\r\n", "+PONG\r\n+PONG\r\n");
}

int main(void) {
    int fd = connect_server();
    if (fd == -1) {
        return 1;
    }

    test_commands(fd);
    test_expiry(fd);
    test_errors(fd);
    test_network(fd);

    close(fd);
    
    printf("\n%d failed\n", failed);

    return failed == 0 ? 0 : 1;
}