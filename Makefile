CC := cc
CFLAGS := -std=c11 -Wall -Wextra -pedantic -O2
TARGET := aerobics_demo
SRCS := main.c ml_aerobics.c
OBJS := $(SRCS:.c=.o)

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c ml_aerobics.h
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)
