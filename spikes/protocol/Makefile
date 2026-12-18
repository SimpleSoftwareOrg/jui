BUILD_DIR ?= build
CC ?= cc
CLANG ?= clang
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion -Werror
SANITIZE_FLAGS = -std=c11 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined
FUZZ_FLAGS = -std=c11 -O1 -g -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined

LIBRARY_SOURCES = src/json_tokenizer.c src/jui_codes.c src/store.c src/tables.c src/data_model.c \
	src/builder.c src/commit.c src/inspect.c
LIBRARY_HEADERS = $(wildcard src/*.h)
CONFORMANCE_DIR = $(BUILD_DIR)/conformance

.PHONY: all clean library bench chunk-test sanitized fuzz fuzz-tiny conformance $(CONFORMANCE_DIR)/cases.c

all: library bench chunk-test

library: $(BUILD_DIR)/libjui_protocol.a

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/libjui_protocol.a: $(LIBRARY_SOURCES) $(LIBRARY_HEADERS) | $(BUILD_DIR)
	rm -f $@
	for source in $(LIBRARY_SOURCES); do \
		$(CC) $(CFLAGS) -c $$source -o $(BUILD_DIR)/$$(basename $$source .c).o || exit 1; \
	done
	ar rcs $@ $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(LIBRARY_SOURCES))

bench: $(BUILD_DIR)/bench

$(BUILD_DIR)/bench: bench/bench.c $(BUILD_DIR)/libjui_protocol.a
	$(CC) $(CFLAGS) -Isrc bench/bench.c $(BUILD_DIR)/libjui_protocol.a -o $@

chunk-test: $(BUILD_DIR)/chunk_test

$(BUILD_DIR)/chunk_test: test/chunk_test.c $(LIBRARY_SOURCES) $(LIBRARY_HEADERS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -Isrc test/chunk_test.c $(LIBRARY_SOURCES) -o $@

sanitized: $(BUILD_DIR)/chunk_test_sanitized

$(BUILD_DIR)/chunk_test_sanitized: test/chunk_test.c $(LIBRARY_SOURCES) $(LIBRARY_HEADERS) | $(BUILD_DIR)
	$(CLANG) $(SANITIZE_FLAGS) -Isrc test/chunk_test.c $(LIBRARY_SOURCES) -o $@

fuzz: $(BUILD_DIR)/fuzz_protocol

$(BUILD_DIR)/fuzz_protocol: fuzz/fuzz_protocol.c $(LIBRARY_SOURCES) $(LIBRARY_HEADERS) | $(BUILD_DIR)
	$(CLANG) $(FUZZ_FLAGS) -Isrc fuzz/fuzz_protocol.c $(LIBRARY_SOURCES) -o $@

TINY_CAPS = -DJUI_JSON_DEPTH_CAP=16 -DJUI_STRING_CAP=64 -DJUI_NUMBER_CAP=24 -DJUI_KEY_PATH_CAP=32 \
	-DJUI_ATOM_LENGTH_CAP=16 -DJUI_SURFACE_CAP=2 -DJUI_COMPONENT_CAP=8 -DJUI_COMPONENT_SLOT_CAP=16 \
	-DJUI_PROPERTY_CAP=16 -DJUI_EDGE_CAP=16 -DJUI_ATOM_CAP=32 -DJUI_ATOM_SLOT_CAP=64 -DJUI_DATA_NODE_CAP=32 \
	-DJUI_ARENA_BYTES=512 -DJUI_ATOM_ARENA_BYTES=256 -DJUI_LIST_INDEX_CAP=8 -DJUI_DATA_PATH_CAP=32

fuzz-tiny: $(BUILD_DIR)/fuzz_protocol_tiny

$(BUILD_DIR)/fuzz_protocol_tiny: fuzz/fuzz_protocol.c $(LIBRARY_SOURCES) $(LIBRARY_HEADERS) | $(BUILD_DIR)
	$(CLANG) $(FUZZ_FLAGS) $(TINY_CAPS) -Isrc fuzz/fuzz_protocol.c $(LIBRARY_SOURCES) -o $@

PYTHON ?= python3
CONFORMANCE_SOURCES = conformance/runner.c conformance/rut_jui.c conformance/json_compare.c
CONFORMANCE_HEADERS = conformance/rut.h conformance/conformance_cases.h conformance/json_compare.h

conformance: $(BUILD_DIR)/conformance_runner
	$(BUILD_DIR)/conformance_runner --baseline conformance/baseline.txt $(CONFORMANCE_FLAGS)

$(CONFORMANCE_DIR)/cases.c: conformance/gen_cases.py | $(BUILD_DIR)
	test -n "$(A2UI_DIR)" || (echo "set A2UI_DIR to an a2ui checkout" && exit 1)
	mkdir -p $(CONFORMANCE_DIR)
	$(PYTHON) -I conformance/gen_cases.py $(A2UI_DIR) $(CONFORMANCE_DIR)

$(BUILD_DIR)/conformance_runner: $(CONFORMANCE_SOURCES) $(CONFORMANCE_HEADERS) $(CONFORMANCE_DIR)/cases.c \
		$(BUILD_DIR)/libjui_protocol.a
	$(CC) $(CFLAGS) -Wno-overlength-strings -Isrc -Iconformance $(CONFORMANCE_SOURCES) $(CONFORMANCE_DIR)/cases.c \
		$(BUILD_DIR)/libjui_protocol.a -o $@

clean:
	rm -rf $(BUILD_DIR)
