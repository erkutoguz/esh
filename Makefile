CC = gcc
CFLAGS = -std=c11 -O0 -g -Wall -Wextra -fsanitize=address,undefined
LDFLAGS = -fsanitize=address,undefined

.PHONY: all clean

all: esh

esh: esh.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

esh.o: esh.c esh.h
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f *.o esh
