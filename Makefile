CC ?= gcc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2 -D_FORTIFY_SOURCE=3 -fstack-protector-strong -fPIE -pie -Wl,-z,relro,-z,now

BIN_DIR ?= /home/randombro/.local/bin
TARGET = bin/c-mind
SRC = src/main.c

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(SRC)
	@mkdir -p bin
	$(CC) $(CFLAGS) $< -o $@

install: $(TARGET)
	@mkdir -p $(BIN_DIR)
	install -m 755 $(TARGET) $(BIN_DIR)/c-mind
	@echo "Installed c-mind to $(BIN_DIR)/c-mind"

clean:
	rm -rf bin
