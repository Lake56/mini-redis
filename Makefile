server: server.c resp.c resp.h hash_table.c hash_table.h
	gcc -Wall -Wextra -g -fsanitize=address server.c resp.c hash_table.c -o server