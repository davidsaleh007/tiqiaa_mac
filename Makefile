# Simple Makefile for quick building without CMake
CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2
INCLUDES = -Iinclude
LIBUSB_CFLAGS = $(shell pkg-config --cflags libusb-1.0)
LIBUSB_LIBS = $(shell pkg-config --libs libusb-1.0)
LIBS = $(LIBUSB_LIBS)

# Platform-specific libraries
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
    LIBS += -framework CoreFoundation -framework IOKit
else ifeq ($(UNAME_S),Linux)
    LIBS += -lpthread
endif

SRCDIR = src
SOURCES = $(wildcard $(SRCDIR)/*.c)
OBJECTS = $(SOURCES:.c=.o)

# Example sources
EXAMPLE_SEND_SRC = examples/send_example.c
EXAMPLE_CAPTURE_SRC = examples/capture_example.c
EXAMPLE_DEBUG_SRC = examples/debug_capture.c
EXAMPLE_REPLAY_SRC = examples/replay_signal.c
EXAMPLE_LOOPBACK_SRC = examples/test_loopback.c

# Targets
all: libtiqiaa.so tiqiaa_send tiqiaa_capture tiqiaa_debug tiqiaa_replay tiqiaa_loopback

libtiqiaa.so: $(OBJECTS)
	$(CC) -shared -o $@ $^ $(LIBS)

tiqiaa_send: $(EXAMPLE_SEND_SRC) libtiqiaa.so
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< -L. -ltiqiaa

tiqiaa_capture: $(EXAMPLE_CAPTURE_SRC) libtiqiaa.so
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< -L. -ltiqiaa

tiqiaa_debug: $(EXAMPLE_DEBUG_SRC) libtiqiaa.so
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< -L. -ltiqiaa

tiqiaa_replay: $(EXAMPLE_REPLAY_SRC) libtiqiaa.so
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< -L. -ltiqiaa

tiqiaa_loopback: $(EXAMPLE_LOOPBACK_SRC) libtiqiaa.so
	$(CC) $(CFLAGS) $(INCLUDES) -o $@ $< -L. -ltiqiaa

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) $(LIBUSB_CFLAGS) -fPIC -c $< -o $@

clean:
	rm -f $(OBJECTS) libtiqiaa.so tiqiaa_send tiqiaa_capture tiqiaa_debug tiqiaa_replay tiqiaa_loopback

install: libtiqiaa.so
	cp libtiqiaa.so /usr/local/lib/
	cp include/tiqiaa_driver.h /usr/local/include/
	ldconfig

.PHONY: all clean install