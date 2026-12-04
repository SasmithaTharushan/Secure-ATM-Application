CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2
LDLIBS = -lcrypto

.PHONY: all test clean

all: atm

atm: src/main.c src/bank.c src/bank.h
	$(CC) $(CFLAGS) src/main.c src/bank.c -o $@ $(LDLIBS)

test_bank: tests/test_bank.c src/bank.c src/bank.h
	$(CC) $(CFLAGS) tests/test_bank.c src/bank.c -o $@ $(LDLIBS)

test: test_bank
	./test_bank

clean:
	rm -f atm test_bank
