#MT24111

CC = gcc
CFLAGS = -std=gnu11 -O2 -Wall -Wextra -pthread

SRC = src
OBJ = build

SOURCES = $(SRC)/message.c $(SRC)/server_a1.c $(SRC)/server_a2.c $(SRC)/server_a3.c $(SRC)/client.c
DEPS = $(SRC)/common.h $(SRC)/message.h

.PHONY: all clean

all: server_a1 server_a2 server_a3 client

server_a1: $(SRC)/server_a1.c $(SRC)/message.c $(DEPS)
	$(CC) $(CFLAGS) -o $@ $(SRC)/server_a1.c $(SRC)/message.c

server_a2: $(SRC)/server_a2.c $(SRC)/message.c $(DEPS)
	$(CC) $(CFLAGS) -o $@ $(SRC)/server_a2.c $(SRC)/message.c

server_a3: $(SRC)/server_a3.c $(SRC)/message.c $(DEPS)
	$(CC) $(CFLAGS) -o $@ $(SRC)/server_a3.c $(SRC)/message.c

client: $(SRC)/client.c
	$(CC) $(CFLAGS) -o $@ $(SRC)/client.c

clean:
	rm -f server_a1 server_a2 server_a3 client

