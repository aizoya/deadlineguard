# DeadlineGuard
#
#   make test        host unit tests for the freshness guard (Linux/macOS, gcc or clang)
#   make check-qnx   type-check the QNX sources on the host against a stub header
#   make qnx         build the target binaries with QNX SDP 8.0 (source qnxsdp-env.sh first)
#
# SPDX-License-Identifier: Apache-2.0

CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Werror -D_POSIX_C_SOURCE=200809L
QCC     ?= qcc
QARCH   ?= gcc_ntox86_64
QCFLAGS ?= -V$(QARCH) -O2 -Wall -Wextra -Iinclude

BUILD   := build

.PHONY: all test check-qnx qnx clean

all: test check-qnx

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_guard: tests/test_guard.c src/dg_guard.c include/dg_guard.h | $(BUILD)
	$(CC) $(CFLAGS) -Iinclude -o $@ tests/test_guard.c src/dg_guard.c

test: $(BUILD)/test_guard
	./$(BUILD)/test_guard

# Host-side type check only: tools/qnx_stub declares the QNX 8.0 kernel calls
# with their documented signatures. It proves nothing about runtime behaviour.
check-qnx:
	$(CC) -std=gnu11 -Wall -Wextra -Werror -fsyntax-only -Iinclude -Itools/qnx_stub src/dg_range_srv.c
	$(CC) -std=gnu11 -Wall -Wextra -Werror -fsyntax-only -Iinclude -Itools/qnx_stub src/dg_cockpit.c
	@echo "QNX sources type-check against the stub (not a target build)"

qnx: | $(BUILD)
	$(QCC) $(QCFLAGS) -o $(BUILD)/dg_range_srv src/dg_range_srv.c
	$(QCC) $(QCFLAGS) -o $(BUILD)/dg_cockpit src/dg_cockpit.c src/dg_guard.c

clean:
	rm -rf $(BUILD)
