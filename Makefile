server: server.c resp.c resp.h
	gcc -Wall -Wextra -g -fsanitize=address server.c resp.c -o server