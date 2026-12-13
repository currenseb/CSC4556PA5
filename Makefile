CC = gcc
CFLAGS = -Wall -Wextra -Wno-sign-compare -g

all: tinyFSDemo

tinyFSDemo: tinyFSDemo.o libDisk.o tinyFS.o
	$(CC) $(CFLAGS) -o tinyFSDemo tinyFSDemo.o libDisk.o tinyFS.o

tinyFSDemo.o: tinyFSDemo.c tinyFS.h tinyFS_errno.h
	$(CC) $(CFLAGS) -c tinyFSDemo.c

libDisk.o: libDisk.c libDisk.h tinyFS_errno.h
	$(CC) $(CFLAGS) -c libDisk.c

tinyFS.o: tinyFS.c tinyFS.h libDisk.h tinyFS_errno.h
	$(CC) $(CFLAGS) -c tinyFS.c

clean:
	rm -f *.o tinyFSDemo

.PHONY: all clean