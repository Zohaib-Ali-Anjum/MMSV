# Makefile for Multithreaded Magic Square Validator (MMSV)
# COMP2006 - Operating Systems, Curtin University Dubai

CC     = gcc
CFLAGS = -Wall -Wextra -pthread -std=c99
TARGET = mmsv

all: $(TARGET)

$(TARGET): mmsv.c
	$(CC) $(CFLAGS) -o $(TARGET) mmsv.c

# Run against the bundled sample inputs
test: $(TARGET)
	./$(TARGET) valid_3x3.txt
	./$(TARGET) invalid_3x3.txt
	./$(TARGET) valid_4x4.txt

clean:
	rm -f $(TARGET)

.PHONY: all test clean
