CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE

all: server client

server: server.c commands.c line_io.c commands.h line_io.h protocol.h
	$(CC) $(CFLAGS) server.c commands.c line_io.c -o server

client: client.c line_io.c line_io.h protocol.h
	$(CC) $(CFLAGS) client.c line_io.c -o client

clean:
	rm -f server client

.PHONY: all clean
