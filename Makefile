CC      ?= gcc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SRC      = hashtable.c hashtable.h

all: test_trace test_week3 bench

# ---------------------------------- tuan 2 ----------------------------------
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

# ---------------------------------- tuan 3 ----------------------------------
test_week3: test_week3.c $(SRC)
	$(CC) $(CFLAGS) -o $@ test_week3.c hashtable.c

test3: test_week3
	./test_week3

asan3: test_week3.c $(SRC)
	$(CC) -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-omit-frame-pointer -o test_week3_asan test_week3.c hashtable.c
	./test_week3_asan

bench: bench.c $(SRC)
	$(CC) $(CFLAGS) -o $@ bench.c hashtable.c -lm

selftest: bench
	./bench selftest

# Chay toan bo thi nghiem (khoang 3-4 phut) roi gom so lieu + ve bieu do.
#   main    : m = 100003, 20 seed, 5 muc alpha, 3 chien luoc (khoa ngau nhien, ho universal)
#   robust  : m = 1009, 4 loai dau vao x 2 ham bam (universal / k mod m)
#   churn   : m = 10007, xoa+chen lien tuc, 6 chinh sach dung lai tombstone
#   finite  : kiem tra hieu ung kich thuoc huu han (m = 10007, 1000003)
experiments: bench
	mkdir -p evidence
	./bench selftest > evidence/selftest_output.txt
	./bench main   --m 100003  --seeds 20 --out evidence/main.csv
	./bench main   --m 10007   --seeds 20 --out evidence/main_m10007.csv
	./bench main   --m 1000003 --seeds 20 --out evidence/main_m1000003.csv
	./bench robust --m 1009    --seeds 20 --out evidence/robust.csv
	./bench churn  --m 10007   --seeds 10 --out evidence/churn.csv

plots:
	python3 analyze.py

# Ghi moi truong chay (CPU, OS, compiler, co bien dich) cho bao cao
env:
	mkdir -p evidence
	( echo "date (UTC): $$(date -u +%Y-%m-%dT%H:%M:%SZ)"; \
	  echo "cpu       : $$(lscpu 2>/dev/null | sed -n 's/^Model name: *//p' | head -n 1)"; \
	  echo "cores     : $$(nproc 2>/dev/null)"; \
	  echo "system    : $$(uname -sr)"; \
	  echo "compiler  : $$($(CC) --version | head -n 1)"; \
	  echo "flags     : $(CFLAGS)"; \
	  echo "python    : $$(python3 --version 2>&1)" ) | tee evidence/environment_week3.txt

clean:
	rm -f test_trace test_trace_asan test_week3 test_week3_asan bench

.PHONY: all test asan evidence test3 asan3 selftest experiments plots env clean
