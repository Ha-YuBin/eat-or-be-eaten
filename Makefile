CC = gcc
CFLAGS = -Wall -g -Iinclude
SRCS = $(wildcard src/*.c)

eat: $(SRCS) include/game.h
	$(CC) $(CFLAGS) -o eat $(SRCS) -lpthread

clean:
	rm -f eat