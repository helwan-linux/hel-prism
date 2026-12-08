CC ?= gcc
CFLAGS ?= -O2 -Wall

helwan-prism: helwan-prism.c ui.c engine.c game.h
	$(CC) $(CFLAGS) $(CPPFLAGS) helwan-prism.c ui.c engine.c -o $@ $(LDFLAGS) $(shell pkg-config --cflags --libs gtk+-3.0) -lm

check: tools/check.c engine.c game.h
	$(CC) $(CFLAGS) -I. $(shell pkg-config --cflags cairo) tools/check.c engine.c -o tools/check -lm
	./tools/check levels/*.lvl

clean:
	rm -f helwan-prism tools/check

.PHONY: check clean
