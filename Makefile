SRCS=wlw.c main.c fonttool.c fontconfig.h
CC=tcc
CFLAGS=-std=c99 -pedantic -Wall -Wextra -Werror -Wno-unused-function
CFLAGS+=-g -static

default: main font.pgm
	./main

main: main.c wlw.c
	$(CC) $(CFLAGS) main.c -o main

fonttool: fonttool.c fontconfig.h
	$(CC) $(CFLAGS) fonttool.c -lfreetype -o fonttool \
	   -DFONT_SRC=$$(fc-list "Aporetic Sans Mono:style=Regular" -f'"%{file}"')

font.pgm: fonttool
	./fonttool

$(SRCS): %: always
	indent -pmt -gnu -nut -sar $@

always: ;

