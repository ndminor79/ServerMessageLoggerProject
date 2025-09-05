CC=gcc
CFLAGS=-Wall -pedantic -g
OBJECTS=logger.o

all: logger
logger.o: logger.c
	$(CC) $(CFLAGS) -c logger.c
logger: logger.o
	$(CC) $(CFLAGS) -o logger logger.o

.PHONY: clean
clean:
	rm *.o logger
