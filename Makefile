CC      = gcc
CFLAGS  = -std=c11 -D_POSIX_C_SOURCE=200809L -O0 -g -Wall -Wextra -fsanitize=address,undefined
LDFLAGS = -fsanitize=address,undefined

BUILD = build
SRCS  = main.c lexer.c parser.c exec.c builtins.c util.c
OBJS  = $(SRCS:%.c=$(BUILD)/%.o)
BIN   = $(BUILD)/esh

.PHONY: all clean

all: $(BIN)

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD)/%.o: %.c esh.h | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)
