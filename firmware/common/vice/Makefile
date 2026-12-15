# The VICE link (vice_link.h): the C64 emulator VICE's SID writes over USB, played at their time.
#   make check    host test
check:
	mkdir -p build-host
	cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g vice_link_test.c vice_link.c -o build-host/vice_link_test
	build-host/vice_link_test

.PHONY: check
