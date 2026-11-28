# CUPS filter for the Panasonic KX-FLM651/653. Requires: gcc make cups-devel jbigkit-devel libusb1-devel
# (Debian: libcups2-dev libjbig-dev libusb-1.0-0-dev).
CC      ?= gcc
CFLAGS  ?= -O2 -g
CFLAGS  += -Wall -Wextra -std=gnu11 $(shell cups-config --cflags)
LDLIBS  += $(shell cups-config --image --libs) -ljbig

OUTDIR  = out
BIN     = $(OUTDIR)/rastertokxflm
OBJS    = $(addprefix $(OUTDIR)/,rastertokxflm.o geometry.o dither.o band.o buf.o monitor.o status.o usb.o)

STATUS  = $(OUTDIR)/kxflm-status
STATUS_OBJS = $(addprefix $(OUTDIR)/,kxflm-status.o status.o usb.o)
CFLAGS += $(shell pkg-config --cflags libusb-1.0)
STATUS_LIBS = $(shell pkg-config --libs libusb-1.0)
LDLIBS += $(STATUS_LIBS)

VERSION   = 0.1.0

prefix    ?= /usr
udevdir   ?= $(prefix)/lib/udev/rules.d

all: $(BIN) $(STATUS)

$(OUTDIR)/%.o: src/%.c | $(OUTDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OUTDIR):
	mkdir -p $@

$(BIN): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(STATUS): $(STATUS_OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(STATUS_LIBS)

install: all
	install -D -m 755 $(BIN) $(DESTDIR)$(prefix)/lib/cups/filter/rastertokxflm
	install -D -m 755 $(STATUS) $(DESTDIR)$(prefix)/bin/kxflm-status
	install -D -m 644 KX-FLM651.ppd $(DESTDIR)$(prefix)/share/cups/model/panasonic/KX-FLM651.ppd
	install -D -m 644 data/70-kxflm651.rules $(DESTDIR)$(udevdir)/70-kxflm651.rules

tests/mkraster: tests/mkraster.o $(OUTDIR)/geometry.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

# tests/ is optional (not kept in the repository)
test: all
	@if [ -d tests ]; then \
		$(MAKE) tests/mkraster && sh tests/test_filter.sh && python3 tests/test_status.py && sh tests/test_monitor.sh; \
	else \
		echo "tests/ directory not present - skipping tests"; \
	fi

# Binary RPM: make rpm (tar.gz in out/ is an intermediate input for rpmbuild -tb)
dist:
	mkdir -p $(OUTDIR)
	tar czf $(OUTDIR)/kxflm651-$(VERSION).tar.gz --transform 's,^,kxflm651-$(VERSION)/,' \
		Makefile LICENSE kxflm651.spec KX-FLM651.ppd data src/*.c src/*.h

# RPM and SRPM land flat in out/ (build tree in out/rpmbuild)
rpm: dist
	rpmbuild -tb $(OUTDIR)/kxflm651-$(VERSION).tar.gz \
		--define "_topdir $(CURDIR)/$(OUTDIR)/rpmbuild" \
		--define "_rpmdir $(CURDIR)/$(OUTDIR)" \
		--define "_rpmfilename %%{NAME}-%%{VERSION}-%%{RELEASE}.%%{ARCH}.rpm"

# Debian package: make deb (needs dpkg-dev debhelper); the .deb lands in out/
deb:
	dpkg-buildpackage -us -uc -b
	mkdir -p $(OUTDIR)
	mv ../kxflm651_$(VERSION)-1_*.deb $(OUTDIR)/
	rm -f ../kxflm651_$(VERSION)-1_*.buildinfo ../kxflm651_$(VERSION)-1_*.changes

clean:
	rm -f tests/mkraster src/*.o tests/*.o
	rm -rf $(OUTDIR)

.PHONY: all install test dist rpm deb clean
