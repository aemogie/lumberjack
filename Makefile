SRCS=wlw.c main.c fonttool.c
CC=gcc
CFLAGS=-ansi -pedantic -Wall -Wextra -Werror -Wno-unused-function
CFLAGS+=-ggdb -O0

default: main
	./main

main: main.c wlw.c
	$(CC) $(CFLAGS) main.c -o main

fonttool: fonttool.c
	$(CC) -Wall -Wextra -lfreetype fonttool.c -o fonttool

font.pgm: fonttool
	./fonttool $(shell fc-list "Aporetic Sans Mono:style=Regular" -f"%{file}") font.pgm

$(SRCS): %: always
	@indent -gnu -nut -sar $(shell sed -n \
	               -e 's/^typedef.* (\*\([^)]*\).*;$$/-T\1/p' \
	               -e 's/^typedef.* \([^ ]*\);$$/-T\1/p' \
	               -e 's/^} \([^ ]*\);$$/-T\1/p' $@) $@

always: ;

