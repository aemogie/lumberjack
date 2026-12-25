SRCS=wlw.c main.c fonttool.c fontconfig.h
CC=gcc
CFLAGS=-ansi -pedantic -Wall -Wextra -Werror -Wno-unused-function
CFLAGS+=-ggdb -O0

default: main font.pgm
	./main

main: main.c wlw.c
	$(CC) $(CFLAGS) main.c -o main

fonttool: fonttool.c fontconfig.h
	$(CC) -Wall -Wextra -lfreetype fonttool.c -o fonttool \
	   -DFONT_SRC=$$(fc-list "Aporetic Sans Mono:style=Regular" -f'"%{file}"')

font.pgm: fonttool
	./fonttool

$(SRCS): %: always
	@indent -pmt -gnu -nut -sar $(shell sed -n \
	               -e 's/^typedef.* (\*\([^)]*\).*;$$/-T\1/p' \
	               -e 's/^typedef.* \([^ ]*\);$$/-T\1/p' \
	               -e 's/^} \([^ ]*\);$$/-T\1/p' $@) $@

always: ;

