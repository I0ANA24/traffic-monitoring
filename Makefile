CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE -Icommon

all: bin/server bin/client

bin/server: server/server.c server/commands.c server/commands.h common/line_io.c common/line_io.h common/protocol.h server/sessions.c server/sessions.h server/db.c server/db.h server/speed_limit.c server/speed_limit.h server/news.c server/news.h
	mkdir -p bin
	$(CC) $(CFLAGS) server/server.c server/commands.c server/sessions.c server/db.c server/speed_limit.c server/news.c common/line_io.c -o bin/server -lsqlite3

bin/client: client/client.c common/line_io.c common/line_io.h common/protocol.h
	mkdir -p bin
	$(CC) $(CFLAGS) client/client.c common/line_io.c -o bin/client

clean:
	rm -f bin/server bin/client

.PHONY: all clean
