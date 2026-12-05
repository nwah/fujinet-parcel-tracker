PRODUCT = parcel

# The UI is plain conio text; src/<platform>/ adds only the home-screen box
# and (Atari) the carrier logos.
PLATFORMS += atari apple2

# SRC_DIRS may use the literal %PLATFORM% token, which expands to the chosen
# PLATFORM plus any of its combos.
SRC_DIRS = src src/%PLATFORM%

# 5.1.x has network_set_parser(PARSER_HTML) and the CSS-selector query that
# this app is built on. Pinned: a major release can change the API. To build
# against a local checkout:
#   make atari FUJINET_LIB=../fujinet-lib
FUJINET_LIB = 5.1.1

# platforms/atari.mk copies the boot executable to this name inside the disk
# image but never defines it. picoboot runs the first file on the disk.
EXEC_NAME_ATARI = AUTORUN.SYS

include mekkogx/toplevel-rules.mk

# A build that shows every carrier's detail screen with fake data and no
# network (see LOGO_DEMO in src/main.c and src/track.c). Objects are shared
# with the normal build, so the two that depend on the define are removed
# before and after to keep a plain `make atari` a normal build.
ifeq ($(PLATFORM),)
.PHONY: logo-demo
DEMO_OBJS = build/parcel/atari/src/main.o build/parcel/atari/src/track.o

logo-demo:
	rm -f $(DEMO_OBJS)
	$(MAKE) atari CFLAGS_EXTRA=-DLOGO_DEMO
	rm -f $(DEMO_OBJS)
endif
