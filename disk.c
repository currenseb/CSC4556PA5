#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "libDisk.h"

int openDisk(char *filename, int nBytes)
{
    int disk;

    if (filename == NULL || nBytes < 0 || (nBytes > 0 && nBytes < BLOCKSIZE)) {
        return -1;
    }

    // scneario where we open an existing disk without overwriting it
    if (nBytes == 0) {
        disk = open(filename, O_RDWR); // this stores the file descriptor in disk

        if (disk < 0)
            return -1;

        return disk;
    }

    // here we round down to the nearest multiple of BLOCKSIZE
    nBytes = (nBytes / BLOCKSIZE) * BLOCKSIZE;

    // now we finally create or overwrite the disk file
    disk = open(filename, O_RDWR | O_CREAT | O_TRUNC, 0666);

    if (disk < 0) {
        return -1;
    }

    // set the disk to the correct size
    if (ftruncate(disk, nBytes) < 0) { // this function changes the size of a file to the bytes we want it to be
        close(disk);
        return -1;
    }

    return disk;
}

int closeDisk(int disk)
{
    if (close(disk) < 0) {
        return -1;
    }

    return 0;
}

int readBlock(int disk, int bNum, void *block)
{
    struct stat diskInfo; // structure for how we will store information about the UNIX file

    if (disk < 0 || bNum < 0 || block == NULL) {
        return -1;
    }

    // get the disk size and verify the descriptor
    if (fstat(disk, &diskInfo) < 0) {
        return -1;
    }

    // now make sure the block exists within the disk
    if (bNum >= diskInfo.st_size / BLOCKSIZE) {
        return -1;
    }

    off_t offset = (off_t)bNum * BLOCKSIZE;

    // make sure we move to the beginning of the requested block and read exactly one block
    if (lseek(disk, offset, SEEK_SET) < 0) {
        return -1;
    }

    if (read(disk, block, BLOCKSIZE) != BLOCKSIZE) {
        return -1;
    }

    return 0; // success
}

int writeBlock(int disk, int bNum, void *block)
{
    struct stat diskInfo;

    if (disk < 0 || bNum < 0 || block == NULL) {
        return -1;
    }

    // a couple of verifications like in the read block fucntion
    if (fstat(disk, &diskInfo) < 0) {
        return -1;
    }

    if (bNum >= diskInfo.st_size / BLOCKSIZE) {
        return -1;
    }

    off_t offset = (off_t)bNum * BLOCKSIZE;

    // now move to the beginning of the requested block
    if (lseek(disk, offset, SEEK_SET) < 0) {
        return -1;
    }

    // write exactly one block
    if (write(disk, block, BLOCKSIZE) != BLOCKSIZE) {
        return -1;
    }

    return 0;
}

