#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libDisk.h"
#include "tinyFS.h"

// as defined in the instructions
#define SUPERBLOCK 1
#define INODE 2
#define FILE_EXTENT 3
#define FREE_BLOCK 4
#define MAGIC_NUMBER 0x44

int tfs_mkfs(char *filename, int nBytes)
{
    int disk;
    int numBlocks;
    unsigned char block[BLOCKSIZE];

    if (nBytes < BLOCKSIZE) {
        return -1;
    }

    numBlocks = nBytes / BLOCKSIZE;

    if (numBlocks > 256) {
        return -1;
    }

    // now we actually create the disk and store the file descriptor
    disk = openDisk(filename, nBytes);

    if (disk < 0) {
        return -1;
    }

    // initialize the superblock
    memset(block, 0, BLOCKSIZE);

    block[0] = SUPERBLOCK;
    block[1] = MAGIC_NUMBER;
    block[2] = (numBlocks > 1) ? 1 : 0;

    // now write the superblock to block 0
    if (writeBlock(disk, 0, block) < 0) {
        closeDisk(disk);
        return -1;
    }

    // now initialize all remaining blocks as free blocks
    for (int i = 1; i < numBlocks; i++) {
        memset(block, 0, BLOCKSIZE);

        block[0] = FREE_BLOCK;
        block[1] = MAGIC_NUMBER;

        // points to the next free block
        if (i < numBlocks - 1) {
            block[2] = i + 1;
        }
        else {
            block[2] = 0;
        }

        // write the free block to the disk
        if (writeBlock(disk, i, block) < 0) {
            closeDisk(disk);
            return -1;
        }
    }

    if (closeDisk(disk) < 0) {
        return -1;
    }

    return 0;
}
