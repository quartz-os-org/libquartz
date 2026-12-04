CC ?= cc
CFLAGS ?= -O2
BUILD ?= build
PREFIX ?= /usr/local

.PHONY: all install check
all: $(BUILD)/libquartz.so $(BUILD)/libquartz.pc $(BUILD)/quartz-logs

$(BUILD):
	mkdir -p "$@"

$(BUILD)/libquartz.so.0: quartz.c session.c gem-registry.c quartz.h local.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c17 -Wall -Wextra -Wpedantic -fPIC \
		-shared -Wl,-soname,libquartz.so.0 $(LDFLAGS) -o "$@" quartz.c session.c gem-registry.c $(LDLIBS)

$(BUILD)/libquartz.so: $(BUILD)/libquartz.so.0
	ln -sf libquartz.so.0 "$@"

$(BUILD)/libquartz.pc: libquartz.pc | $(BUILD)
	cp "$<" "$@"

$(BUILD)/quartz-logs: quartz-logs.c quartz.c quartz.h local.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c17 -Wall -Wextra -Wpedantic \
		$(LDFLAGS) -o "$@" quartz-logs.c quartz.c

$(BUILD)/check-session: check-session.c quartz.h $(BUILD)/libquartz.so
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c17 -Wall -Wextra -Wpedantic \
		-o "$@" "$<" -L"$(BUILD)" -lquartz

check: $(BUILD)/check-session
	LD_LIBRARY_PATH="$(abspath $(BUILD))" "$(BUILD)/check-session"

install: all
	install -Dm0755 "$(BUILD)/quartz-logs" "$(DESTDIR)$(PREFIX)/bin/quartz-logs"
	install -d "$(DESTDIR)$(PREFIX)/lib/pkgconfig" "$(DESTDIR)$(PREFIX)/include"
	install -m 0755 "$(BUILD)/libquartz.so.0" "$(DESTDIR)$(PREFIX)/lib/"
	ln -sf libquartz.so.0 "$(DESTDIR)$(PREFIX)/lib/libquartz.so"
	install -m 0644 libquartz.pc "$(DESTDIR)$(PREFIX)/lib/pkgconfig/"
	install -m 0644 quartz.h "$(DESTDIR)$(PREFIX)/include/"
