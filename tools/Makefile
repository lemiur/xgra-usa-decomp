# The C tools, built with the host gcc (in WSL on Windows): each tools/NAME.c becomes build/bin/NAME.
#   make -C tools                      build all of them
#   make -C tools ../build/bin/NAME    build one

CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=gnu11
BIN = ../build/bin

all: $(patsubst %.c,$(BIN)/%,$(wildcard *.c))

$(BIN)/%: %.c $(wildcard *.h)
	@mkdir -p $(BIN)
	$(CC) $(CFLAGS) -o $@ $< -lm -lpthread

.PHONY: all
