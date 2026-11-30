CC = cc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror
all: build/server
build/server: src/server.c
	mkdir -p build
	$(CC) $(CFLAGS) src/server.c -o $@
test: all
	python3 -m unittest discover -s tests -v
clean:
	rm -rf build
.PHONY: all test clean
