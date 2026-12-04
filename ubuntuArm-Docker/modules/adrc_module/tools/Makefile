# libadrc + adrcctl (user space). Build natively on the KR260 or in the
# arm64 build container:  make            ->  libadrc.a, adrcctl
CC      ?= gcc
CFLAGS  ?= -O2 -g
CFLAGS  += -std=c11 -D_DEFAULT_SOURCE -Wall -Wextra -Wshadow
AR      ?= ar
PREFIX  ?= /usr/local

all: libadrc.a adrcctl

adrc.o: adrc.c adrc.h
	$(CC) $(CFLAGS) -c -o $@ adrc.c

libadrc.a: adrc.o
	$(AR) rcs $@ $^

adrcctl: adrcctl.c adrc.h libadrc.a
	$(CC) $(CFLAGS) -o $@ adrcctl.c libadrc.a -lm

install: all
	install -D -m 0755 adrcctl   $(DESTDIR)$(PREFIX)/bin/adrcctl
	install -D -m 0644 libadrc.a $(DESTDIR)$(PREFIX)/lib/libadrc.a
	install -D -m 0644 adrc.h    $(DESTDIR)$(PREFIX)/include/adrc.h

clean:
	rm -f adrc.o libadrc.a adrcctl

.PHONY: all install clean
