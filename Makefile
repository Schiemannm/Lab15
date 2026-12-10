CC      = gcc
CFLAGS  = -Wall -Wextra -g
LDLIBS  = -pthread
OBJS    = showctl.o cues.o artnet.o

all: showctl

showctl: $(OBJS)
	$(CC) $(CFLAGS) -o showctl $(OBJS) $(LDLIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

showctl.o: showctl.c cues.h artnet.h
cues.o: cues.c cues.h
artnet.o: artnet.c artnet.h

clean:
	rm -f showctl $(OBJS)

.PHONY: all clean