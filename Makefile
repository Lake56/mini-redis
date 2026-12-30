server: server.c resp.c resp.h hash_table.c hash_table.h command.c command.h event_loop.c event_loop.h expire.c expire.h aof.c aof.h
	gcc -Wall -Wextra -g -fsanitize=address server.c resp.c hash_table.c command.c event_loop.c expire.c aof.c -o server

server_release: server.c resp.c resp.h hash_table.c hash_table.h command.c command.h event_loop.c event_loop.h expire.c expire.h aof.c aof.h
	gcc -Wall -Wextra -O2 server.c resp.c hash_table.c command.c event_loop.c expire.c aof.c -o server_release

test_commands: test_commands.c
	gcc -Wall -Wextra -g test_commands.c -o test_commands

test: test_commands
	./test_commands

.PHONY: test