server: server.c resp.c resp.h hash_table.c hash_table.h command.c command.h
	gcc -Wall -Wextra -g -fsanitize=address server.c resp.c hash_table.c command.c -o server