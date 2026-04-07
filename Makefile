CC := cc
CFLAGS := -std=c11 -Wall -Wextra -pedantic -O2
TARGET := aerobics_demo
SRCS := main.c ml_aerobics_core.c ml_aerobics_session.c
OBJS := $(SRCS:.c=.o)
LDLIBS := -lm

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDLIBS)

%.o: %.c ml_aerobics.h
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJS) $(TARGET)
