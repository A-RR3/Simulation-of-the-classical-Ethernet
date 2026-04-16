CC = gcc
CFLAGS = -D_POSIX_C_SOURCE=200809L -Wall -Wextra -std=c11 -pedantic

all: bus station

bus: bus.c common.h
	$(CC) $(CFLAGS) -o bus bus.c

station: station.c common.h
	$(CC) $(CFLAGS) -o station station.c

clean:
	rm -f bus station bus.exe station.exe *.log
