.PHONY: all clean

COMPONENTS := game-server astronaut-client astronaut-display-client outer-space-display
BUILD_FLAGS ?= -O2 -g -Wall -Wextra -I..

all clean:
	@set -e; for component in $(COMPONENTS); do \
		$(MAKE) -C $$component $@ CFLAGS="$(BUILD_FLAGS)"; \
	done
