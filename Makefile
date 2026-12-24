CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SRC      = hashtable.c hashtable.h

all: test_trace

test_trace: test_week1_trace.c $(SRC)
	$(CC) $(CFLAGS) -o $@ test_week1_trace.c hashtable.c

test: test_trace
	./test_trace

# Chay lai voi AddressSanitizer + UBSanitizer (bat ro ri bo nho, tran so, truy cap ngoai mang)
asan: test_week1_trace.c $(SRC)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer -o test_trace_asan test_week1_trace.c hashtable.c
	./test_trace_asan

# Luu ket qua test + moi truong chay vao evidence/
evidence: test_trace
	mkdir -p evidence
	( echo "date (UTC): $$(date -u +%Y-%m-%dT%H:%M:%SZ)"; \
	  echo "compiler  : $$($(CC) --version | head -n 1)"; \
	  echo "system    : $$(uname -sr)"; \
	  echo "flags     : $(CFLAGS)"; echo; ./test_trace ) | tee evidence/week2_test_output.txt

clean:
	rm -f test_trace test_trace_asan

.PHONY: all test asan evidence clean
