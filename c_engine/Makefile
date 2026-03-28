CC=gcc
CFLAGS=-O2 -Wall -Wextra -std=c11

all: demo pybridge

demo: main.o order_book.o
	$(CC) $(CFLAGS) -o demo main.o order_book.o

pybridge: order_book.o py_bridge.o
	$(CC) -shared -o py_bridge.dll order_book.o py_bridge.o

main.o: main.c order_book.h
	$(CC) $(CFLAGS) -c main.c

order_book.o: order_book.c order_book.h
	$(CC) $(CFLAGS) -c order_book.c

py_bridge.o: py_bridge.c order_book.h
	$(CC) $(CFLAGS) -c py_bridge.c

clean:
	rm -f *.o demo py_bridge.dll

