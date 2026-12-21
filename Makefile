CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE -Icommon

SERVER_SOURCES = $(wildcard server/*.c)
CLIENT_SOURCES = $(wildcard client/*.c)
COMMON_SOURCES = $(wildcard common/*.c)
HEADERS = $(wildcard server/*.h common/*.h)

all: bin/server bin/client

bin/server: $(SERVER_SOURCES) $(COMMON_SOURCES) $(HEADERS)
	mkdir -p bin
	$(CC) $(CFLAGS) $(SERVER_SOURCES) $(COMMON_SOURCES) -o bin/server -lsqlite3

bin/client: $(CLIENT_SOURCES) $(COMMON_SOURCES) $(HEADERS)
	mkdir -p bin
	$(CC) $(CFLAGS) $(CLIENT_SOURCES) $(COMMON_SOURCES) -o bin/client

clean:
	rm -f bin/server bin/client

.PHONY: all clean
