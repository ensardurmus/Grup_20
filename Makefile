# Derleyici ve bayraklar
CC      = gcc
CFLAGS  = -Wall -Wextra -g -pthread -Isrc -Isrc/common
LDFLAGS = -pthread

# src altındaki tüm .c dosyalarını otomatik bul
SRCS = $(wildcard src/*.c) $(wildcard src/common/*.c)
OBJS = $(SRCS:.c=.o)
TARGET = ureticituketici

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean