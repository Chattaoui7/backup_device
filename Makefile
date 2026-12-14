BUILD_DIR := ./build
BIN       := main

SOURCE_FILES := $(wildcard src/*.c)

CC      := gcc
LDFLAGS := -lm
CFLAGS  := -Wall -Wformat

# Map src/main.c -> build/main.o
OBJ_FILES = $(SOURCE_FILES:src/%.c=$(BUILD_DIR)/%.o)

all: $(BUILD_DIR)/$(BIN)

$(BUILD_DIR)/$(BIN): $(OBJ_FILES) | $(BUILD_DIR)
	$(CC) $^ $(LDFLAGS) -o $@

# Create build directory once
$(BUILD_DIR):
	mkdir -p $@

# Compile sources from src/ into objects in build/
$(BUILD_DIR)/%.o: src/%.c Makefile | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

.PHONY: clean run all

run: $(BUILD_DIR)/$(BIN)
	sudo ./$(BUILD_DIR)/$(BIN)

clean:
	rm -rf $(BUILD_DIR)