VPATH = .:src
CFLAGS=-g -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion \
    -fanalyzer -Wformat=2 -Wformat-overflow=2 -Wformat-truncation=2 \
    -Wshadow -Wundef -Wcast-qual -Wcast-align -Wpointer-arith \
    -Wswitch-enum -DDEBUG #\
    -Werror  -Wmissing-prototypes -Wmissing-declarations

OBJ_DIR := .build/out

ARGV :=

brackish: $(OBJ_DIR)/main.o
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@

$(OBJ_DIR)/main.o: main.o | $(OBJ_DIR)
	mv $^ $@

$(OBJ_DIR):
	mkdir -p $@

python:
	python3 -B -u brackish.py $(ARGV)
