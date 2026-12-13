#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libDisk.h"
#include "tinyFS.h"
#include "tinyFS_errno.h"
#include <sys/stat.h>
#include <ctype.h>

// as defined in the instructions
#define SUPERBLOCK 1
#define INODE 2
#define FILE_EXTENT 3
#define FREE_BLOCK 4
#define MAGIC_NUMBER 0x44
#define INODE_SIZE_OFFSET 15
#define INODE_FIRST_EXTENT_BYTE 19

int disk_size = 0;

typedef struct {
    int inUse;
    int inode;
    int filePointer;
} ResourceTableEntry;

int mounted = 0;

int mounted_disk = -1;

ResourceTableEntry *RT = NULL;
int tableSize = 0;


int tfs_mkfs(char *filename, int nBytes)
{
    int disk;
    int numBlocks;
    unsigned char block[BLOCKSIZE];

    if (nBytes < BLOCKSIZE) {
        printf("Error: Disk size must be at least %d bytes.\n", BLOCKSIZE);
        return TFS_ERR_INVALID_ARG;
    }


    numBlocks = nBytes / BLOCKSIZE;

    if (numBlocks > 256) {
        return TFS_ERR_INVALID_ARG;
    }


    // now we actually create the disk and store the file descriptor
    disk = openDisk(filename, nBytes);

    if (disk < 0) {
        printf("Error creating disk: %s\n", filename);
        return TFS_ERR_INVALID_ARG;
    }

    // initialize the superblock
    memset(block, 0, BLOCKSIZE);

    block[0] = SUPERBLOCK;
    block[1] = MAGIC_NUMBER;
    block[2] = (numBlocks > 1) ? 1 : 0;

    // now write the superblock to block 0
    if (writeBlock(disk, 0, block) < 0) {
        closeDisk(disk);
        printf("Error writing superblock to disk: %s\n", filename);
        return TFS_ERR_DISK_IO;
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
            printf("Error writing free block to disk: %s\n", filename);
            return TFS_ERR_DISK_IO;
        }
    }

    if (closeDisk(disk) < 0) {
        printf("Error closing disk: %s\n", filename);
        return TFS_ERR_DISK_IO;
    }

    return 0;
}

int tfs_mount(char *diskname){

    if (mounted == 1){
        printf("Error: Filesystem is already mounted.\n");
        return TFS_ERR_ALREADY_MOUNTED;
    }

    int disk_f = openDisk(diskname, 0);

    if (disk_f < 0) {
        printf("Error opening disk: %s\n", diskname);
        return TFS_ERR_DISK_IO;
    }

    unsigned char buffer[BLOCKSIZE];

    if (readBlock(disk_f, 0, buffer) < 0){
        closeDisk(disk_f);
        printf("Error reading superblock from disk: %s\n", diskname);
        return TFS_ERR_DISK_IO;
    }

    if (buffer[1] != MAGIC_NUMBER){
        closeDisk(disk_f);
        printf("Error: Invalid magic number in superblock.\n");
        return TFS_ERR_INVALID_ARG;
    }

    if (buffer[0] != SUPERBLOCK){
        closeDisk(disk_f);
        printf("Error: Invalid superblock format.\n");
        return TFS_ERR_INVALID_ARG;
    }

    struct stat diskInfo;

    if (fstat(disk_f, &diskInfo) < 0) {
        closeDisk(disk_f);
        return TFS_ERR_DISK_IO;
    }

    if (diskInfo.st_size % BLOCKSIZE != 0 ||
        diskInfo.st_size / BLOCKSIZE > 256) {
        closeDisk(disk_f);
        return TFS_ERR_INVALID_ARG;
    }

    disk_size = diskInfo.st_size;
    mounted = 1;
    mounted_disk = disk_f;
    return 0;
}

int tfs_unmount(void){
    if (mounted == 0){
        printf("Error: Filesystem is not mounted.\n");   
        return TFS_ERR_NOT_MOUNTED;
    }

    if (closeDisk(mounted_disk) < 0){
        printf("Error closing disk.\n");
        return TFS_ERR_DISK_IO;
    }

    free(RT);
    RT = NULL;
    tableSize = 0;
    disk_size = 0;
    mounted_disk = -1;
    mounted = 0;

    return 0;
}


fileDescriptor tfs_openFile(char *name){

    if (mounted == 0){
        printf("Error: Filesystem is not mounted.\n");
        return TFS_ERR_NOT_MOUNTED;
    }

    if (name == NULL){
        printf("Error: Invalid filename.\n");
        return TFS_ERR_INVALID_ARG;
    }

    size_t nameLen = strlen(name);

    if (nameLen == 0 || nameLen > 10) {
        printf("Error: Invalid filename length.\n");
        return TFS_ERR_INVALID_NAME;
    }

    for (int i = 0; i < nameLen; i++) {
        if (!isalnum((unsigned char)name[i])) {
            return TFS_ERR_INVALID_NAME;
        }
    }

    unsigned char buffer[BLOCKSIZE];

    if (readBlock(mounted_disk, 0, buffer) < 0){
        printf("Error: Failed to read superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    int root_inode = buffer[4];
    int current_inode = root_inode;
    int inodeNum = -1;

    // search for an existing file
    while (current_inode != 0){
        unsigned char inode_buffer[BLOCKSIZE];

        if (readBlock(mounted_disk, current_inode, inode_buffer) < 0){
            printf("Error: Failed to read inode block.\n");
            return TFS_ERR_DISK_IO;
        }

        int len = inode_buffer[4];

        if (nameLen == len && memcmp(&inode_buffer[5], name, len) == 0){
            inodeNum = current_inode;
            break;
        }

        current_inode = inode_buffer[2];
    }

    // find an available resource table entry
    int FD = -1;

    for (int i = 0; i < tableSize; i++) {
        if (RT[i].inUse == 0) {
            FD = i;
            break;
        }
    }

    // expand the resource table if necessary
    if (FD == -1) {
        ResourceTableEntry *temp = realloc(RT,
            (tableSize + 1) * sizeof(ResourceTableEntry));

        if (temp == NULL) {
            printf("Error: Failed to allocate memory for resource table.\n");
            return TFS_ERR_NO_SPACE;
        }

        RT = temp;
        FD = tableSize;
        RT[FD].inUse = 0;
        tableSize++;
    }

    // create a new file if it does not already exist
    if (inodeNum == -1) {

        int freeBlock = buffer[2];

        if (freeBlock == 0) {
            printf("Error: No free blocks available.\n");
            return TFS_ERR_DISK_FULL;
        }

        unsigned char free_buffer[BLOCKSIZE];

        if (readBlock(mounted_disk, freeBlock, free_buffer) < 0){
            printf("Error: Failed to read free block.\n");
            return TFS_ERR_DISK_IO;
        }

        // update the free block linked list
        buffer[2] = free_buffer[2];

        // initialize the new inode
        memset(free_buffer, 0, BLOCKSIZE);

        free_buffer[0] = INODE;
        free_buffer[1] = MAGIC_NUMBER;
        free_buffer[2] = root_inode;
        free_buffer[4] = nameLen;

        memcpy(&free_buffer[5], name, nameLen);

        // update the first inode in the superblock
        buffer[4] = freeBlock;

        if (writeBlock(mounted_disk, freeBlock, free_buffer) < 0) {
            printf("Error: Failed to write inode block.\n");
            return TFS_ERR_DISK_IO;
        }

        if (writeBlock(mounted_disk, 0, buffer) < 0) {
            printf("Error: Failed to write superblock.\n");
            return TFS_ERR_DISK_IO;
        }

        inodeNum = freeBlock;
    }

    // initialize the resource table entry
    RT[FD].inUse = 1;
    RT[FD].inode = inodeNum;
    RT[FD].filePointer = 0;

    return FD;
}

int tfs_closeFile(fileDescriptor FD){

    if (mounted == 0) {
        printf("Error: Filesystem is not mounted.\n");
        return TFS_ERR_NOT_MOUNTED;
    }

    if (RT == NULL || FD < 0 || FD >= tableSize || RT[FD].inUse == 0) {
        printf("Error: Invalid file descriptor.\n");
        return TFS_ERR_BAD_FD;
    }

    RT[FD].inUse = 0;
    RT[FD].inode = -1;
    RT[FD].filePointer = 0;

    return 0;
}

int tfs_writeFile(fileDescriptor FD, char *buffer, int size){

    if (mounted == 0) {
        return TFS_ERR_NOT_MOUNTED;
    }

    if (RT == NULL || FD < 0 || FD >= tableSize || RT[FD].inUse == 0) {
        printf("Error: Invalid file descriptor.\n");
        return TFS_ERR_BAD_FD;
    }

    if (size < 0 || (buffer == NULL && size > 0)) {
        return TFS_ERR_INVALID_ARG;
    }

    unsigned char superblock[BLOCKSIZE];

    if (readBlock(mounted_disk, 0, superblock) < 0) {
        printf("Error: Failed to read superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    int inodeNum = RT[FD].inode;

    unsigned char inode_buffer[BLOCKSIZE];

    if (readBlock(mounted_disk, inodeNum, inode_buffer) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    int currentExtent = inode_buffer[INODE_FIRST_EXTENT_BYTE];

    // determine how many blocks are needed
    int blocksNeeded = size / (BLOCKSIZE - 4);

    if (size % (BLOCKSIZE - 4) != 0) {
        blocksNeeded++;
    }

    // count the available free blocks
    int availableBlocks = 0;
    int currentBlock = superblock[2];

    while (currentBlock != 0) {
        unsigned char block[BLOCKSIZE];

        if (readBlock(mounted_disk, currentBlock, block) < 0) {
            return TFS_ERR_DISK_IO;
        }

        availableBlocks++;
        currentBlock = block[2];
    }

    // count the existing extents that will become free
    currentBlock = currentExtent;

    while (currentBlock != 0) {
        unsigned char block[BLOCKSIZE];

        if (readBlock(mounted_disk, currentBlock, block) < 0) {
            return TFS_ERR_DISK_IO;
        }

        availableBlocks++;
        currentBlock = block[2];
    }

    if (blocksNeeded > availableBlocks) {
        printf("Error: Out of free blocks on disk.\n");
        return TFS_ERR_DISK_FULL;
    }

    // free all of the previous file extents
    while (currentExtent != 0) {
        unsigned char block[BLOCKSIZE];

        if (readBlock(mounted_disk, currentExtent, block) < 0) {
            printf("Error: Failed to read file extent.\n");
            return TFS_ERR_DISK_IO;
        }

        int nextExtent = block[2];

        memset(block, 0, BLOCKSIZE);

        block[0] = FREE_BLOCK;
        block[1] = MAGIC_NUMBER;
        block[2] = superblock[2];

        if (writeBlock(mounted_disk, currentExtent, block) < 0) {
            printf("Error: Failed to write block.\n");
            return TFS_ERR_DISK_IO;
        }

        superblock[2] = currentExtent;
        currentExtent = nextExtent;
    }

    inode_buffer[INODE_FIRST_EXTENT_BYTE] = 0;

    int firstExtent = 0;
    int prevExtent = -1;

    unsigned char prevBuf[BLOCKSIZE];
    int bytesWritten = 0;

    // allocate new file extents
    while (bytesWritten < size) {

        int currExtent = superblock[2];

        if (currExtent == 0) {
            printf("Error: Out of free blocks on disk.\n");
            return TFS_ERR_DISK_FULL;
        }

        unsigned char currBuf[BLOCKSIZE];

        if (readBlock(mounted_disk, currExtent, currBuf) < 0) {
            printf("Error: Failed to read free block.\n");
            return TFS_ERR_DISK_IO;
        }

        superblock[2] = currBuf[2];

        memset(currBuf, 0, BLOCKSIZE);

        currBuf[0] = FILE_EXTENT;
        currBuf[1] = MAGIC_NUMBER;
        currBuf[2] = 0;
        currBuf[3] = 0;

        int chunk = size - bytesWritten;

        if (chunk > BLOCKSIZE - 4) {
            chunk = BLOCKSIZE - 4;
        }

        memcpy(&currBuf[4], buffer + bytesWritten, chunk);

        if (writeBlock(mounted_disk, currExtent, currBuf) < 0) {
            printf("Error: Failed to write block.\n");
            return TFS_ERR_DISK_IO;
        }

        if (firstExtent == 0) {
            firstExtent = currExtent;
        } else {
            prevBuf[2] = currExtent;

            if (writeBlock(mounted_disk, prevExtent, prevBuf) < 0) {
                printf("Error: Failed to write block.\n");
                return TFS_ERR_DISK_IO;
            }
        }

        prevExtent = currExtent;
        memcpy(prevBuf, currBuf, BLOCKSIZE);

        bytesWritten += chunk;
    }

    // update the inode with the new file information
    inode_buffer[INODE_FIRST_EXTENT_BYTE] = firstExtent;

    memcpy(&inode_buffer[INODE_SIZE_OFFSET], &size, sizeof(int));

    if (writeBlock(mounted_disk, inodeNum, inode_buffer) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    // update the free block linked list on disk
    if (writeBlock(mounted_disk, 0, superblock) < 0) {
        printf("Error: Failed to write superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    RT[FD].filePointer = 0;

    return 0;
}

int tfs_deleteFile(fileDescriptor FD){

    if (mounted == 0) {
        return TFS_ERR_NOT_MOUNTED;
    }

    if (RT == NULL || FD < 0 || FD >= tableSize || RT[FD].inUse == 0) {
        printf("Error: Invalid file descriptor.\n");
        return TFS_ERR_BAD_FD;
    }

    unsigned char superblock[BLOCKSIZE];
    unsigned char inode_buffer[BLOCKSIZE];

    if (readBlock(mounted_disk, 0, superblock) < 0) {
        printf("Error: Failed to read superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    int inodeNum = RT[FD].inode;

    if (readBlock(mounted_disk, inodeNum, inode_buffer) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    // remove the inode from the inode linked list
    if (superblock[4] == inodeNum) {
        superblock[4] = inode_buffer[2];
    } else {
        int currentInode = superblock[4];
        int found = 0;

        while (currentInode != 0) {
            unsigned char block[BLOCKSIZE];

            if (readBlock(mounted_disk, currentInode, block) < 0) {
                return TFS_ERR_DISK_IO;
            }

            if (block[2] == inodeNum) {
                block[2] = inode_buffer[2];

                if (writeBlock(mounted_disk, currentInode, block) < 0) {
                    return TFS_ERR_DISK_IO;
                }

                found = 1;
                break;
            }

            currentInode = block[2];
        }

        if (found == 0) {
            return TFS_ERR_DISK_IO;
        }
    }

    int currentBlock = inode_buffer[INODE_FIRST_EXTENT_BYTE];

    // free all file extents
    while (currentBlock != 0) {
        unsigned char block[BLOCKSIZE];

        if (readBlock(mounted_disk, currentBlock, block) < 0) {
            printf("Error: Failed to read file extent.\n");
            return TFS_ERR_DISK_IO;
        }

        int nextBlock = block[2];

        memset(block, 0, BLOCKSIZE);

        block[0] = FREE_BLOCK;
        block[1] = MAGIC_NUMBER;
        block[2] = superblock[2];

        if (writeBlock(mounted_disk, currentBlock, block) < 0) {
            printf("Error: Failed to write block.\n");
            return TFS_ERR_DISK_IO;
        }

        superblock[2] = currentBlock;
        currentBlock = nextBlock;
    }

    // convert the inode itself into a free block
    memset(inode_buffer, 0, BLOCKSIZE);

    inode_buffer[0] = FREE_BLOCK;
    inode_buffer[1] = MAGIC_NUMBER;
    inode_buffer[2] = superblock[2];

    if (writeBlock(mounted_disk, inodeNum, inode_buffer) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    superblock[2] = inodeNum;

    // update the superblock on disk
    if (writeBlock(mounted_disk, 0, superblock) < 0) {
        printf("Error: Failed to write superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    // invalidate all resource table entries for this file
    for (int i = 0; i < tableSize; i++) {
        if (RT[i].inUse == 1 && RT[i].inode == inodeNum) {
            RT[i].inUse = 0;
            RT[i].inode = -1;
            RT[i].filePointer = 0;
        }
    }

    return 0;
}

int tfs_readByte(fileDescriptor FD, char *buffer){

    if (mounted == 0) {
        return TFS_ERR_NOT_MOUNTED;
    }

    if (RT == NULL || FD < 0 || FD >= tableSize || RT[FD].inUse == 0 || buffer == NULL) {
        printf("Error: Invalid parameters for readByte.\n");
        return TFS_ERR_INVALID_PARAMS;
    }

    int FP = RT[FD].filePointer;

    int inodeBlockNum = RT[FD].inode;
    unsigned char inodeBuf[BLOCKSIZE];

    if (readBlock(mounted_disk, inodeBlockNum, inodeBuf) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    int fileSize = 0;
    memcpy(&fileSize, &inodeBuf[INODE_SIZE_OFFSET], sizeof(int));

    if (FP < 0 || FP >= fileSize) {
        return TFS_ERR_EOF;
    }

    int currentExtent = inodeBuf[INODE_FIRST_EXTENT_BYTE];

    int blocksToSkip = FP / (BLOCKSIZE - 4);
    int byteOffset = FP % (BLOCKSIZE - 4);

    unsigned char block[BLOCKSIZE];

    // traverse the linked list to reach the correct extent
    for (int i = 0; i < blocksToSkip; i++) {
        if (currentExtent == 0) {
            return TFS_ERR_DISK_IO;
        }

        if (readBlock(mounted_disk, currentExtent, block) < 0) {
            printf("Error: Failed to read file extent.\n");
            return TFS_ERR_DISK_IO;
        }

        currentExtent = block[2];
    }

    if (currentExtent == 0) {
        return TFS_ERR_DISK_IO;
    }

    if (readBlock(mounted_disk, currentExtent, block) < 0) {
        printf("Error: Failed to read file extent.\n");
        return TFS_ERR_DISK_IO;
    }

    *buffer = block[byteOffset + 4];
    RT[FD].filePointer++;

    return 0;
}

int tfs_seek(fileDescriptor FD, int offset){

    if (mounted == 0) {
        return TFS_ERR_NOT_MOUNTED;
    }

    if (RT == NULL || FD < 0 || FD >= tableSize || RT[FD].inUse == 0) {
        printf("Error: Invalid file descriptor.\n");
        return TFS_ERR_BAD_FD;
    }

    int inodeBlockNum = RT[FD].inode;
    unsigned char inodeBuf[BLOCKSIZE];

    if (readBlock(mounted_disk, inodeBlockNum, inodeBuf) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    int fileSize = 0;
    memcpy(&fileSize, &inodeBuf[INODE_SIZE_OFFSET], sizeof(int));

    if (offset < 0 || offset > fileSize) {
        printf("Error: Invalid offset.\n");
        return TFS_ERR_INVALID_PARAMS;
    }

    RT[FD].filePointer = offset;

    return 0;
}

int tfs_displayFragments(){

    if (mounted == 0) {
        printf("Error: Filesystem is not mounted.\n");
        return TFS_ERR_NOT_MOUNTED;
    }

    int numBlocks = disk_size / BLOCKSIZE;
    unsigned char block[BLOCKSIZE];

    printf("Fragmentation List: ");

    for (int i = 0; i < numBlocks; i++) {

        if (readBlock(mounted_disk, i, block) < 0) {
            printf("Error: Failed to read block.\n");
            return TFS_ERR_DISK_IO;
        }

        if (block[0] == FREE_BLOCK) {
            printf("0 ");
        } else {
            printf("1 ");
        }
    }

    printf("\n");

    return 0;
}

int tfs_defrag(){

    if (mounted == 0) {
        printf("Error: Filesystem is not mounted.\n");
        return TFS_ERR_NOT_MOUNTED;
    }

    int numBlocks = disk_size / BLOCKSIZE;

    unsigned char blocks[256][BLOCKSIZE];
    int blockMap[256];

    // read all blocks into memory
    for (int i = 0; i < numBlocks; i++) {
        if (readBlock(mounted_disk, i, blocks[i]) < 0) {
            printf("Error: Failed to read block.\n");
            return TFS_ERR_DISK_IO;
        }

        blockMap[i] = 0;
    }

    // determine the new location of each occupied block
    int nextBlock = 1;

    for (int i = 1; i < numBlocks; i++) {
        if (blocks[i][0] != FREE_BLOCK) {
            blockMap[i] = nextBlock;
            nextBlock++;
        }
    }

    // update the inode pointer in the superblock
    blocks[0][4] = blockMap[blocks[0][4]];

    // update the free block pointer in the superblock
    if (nextBlock < numBlocks) {
        blocks[0][2] = nextBlock;
    } else {
        blocks[0][2] = 0;
    }

    // update pointers and write occupied blocks
    for (int i = 1; i < numBlocks; i++) {

        if (blocks[i][0] == FREE_BLOCK) {
            continue;
        }

        // update the next inode or next extent pointer
        blocks[i][2] = blockMap[blocks[i][2]];

        // update the first extent pointer if this is an inode
        if (blocks[i][0] == INODE) {
            blocks[i][INODE_FIRST_EXTENT_BYTE] =
                blockMap[blocks[i][INODE_FIRST_EXTENT_BYTE]];
        }

        if (writeBlock(mounted_disk, blockMap[i], blocks[i]) < 0) {
            printf("Error: Failed to write block.\n");
            return TFS_ERR_DISK_IO;
        }
    }

    // initialize all remaining blocks as free blocks
    for (int i = nextBlock; i < numBlocks; i++) {

        unsigned char block[BLOCKSIZE];

        memset(block, 0, BLOCKSIZE);

        block[0] = FREE_BLOCK;
        block[1] = MAGIC_NUMBER;

        if (i < numBlocks - 1) {
            block[2] = i + 1;
        } else {
            block[2] = 0;
        }

        if (writeBlock(mounted_disk, i, block) < 0) {
            printf("Error: Failed to write free block.\n");
            return TFS_ERR_DISK_IO;
        }
    }

    // write the updated superblock
    if (writeBlock(mounted_disk, 0, blocks[0]) < 0) {
        printf("Error: Failed to write superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    // update inode references in the resource table
    for (int i = 0; i < tableSize; i++) {
        if (RT[i].inUse == 1) {
            RT[i].inode = blockMap[RT[i].inode];
        }
    }

    return 0;
}


int tfs_rename(fileDescriptor FD, char* newName){

    if (mounted == 0) {
        return TFS_ERR_NOT_MOUNTED;
    }

    if (RT == NULL || FD < 0 || FD >= tableSize || RT[FD].inUse == 0 || newName == NULL) {
        printf("Error: Invalid parameters for tfs_rename.\n");
        return TFS_ERR_INVALID_PARAMS;
    }

    size_t newNameLen = strlen(newName);

    if (newNameLen == 0 || newNameLen > 10) {
        printf("Error: Invalid new name length.\n");
        return TFS_ERR_INVALID_NAME;
    }

    for (int i = 0; i < newNameLen; i++) {
        if (!isalnum((unsigned char)newName[i])) {
            return TFS_ERR_INVALID_NAME;
        }
    }

    int inodeBlockNum = RT[FD].inode;

    unsigned char superblock[BLOCKSIZE];

    if (readBlock(mounted_disk, 0, superblock) < 0) {
        return TFS_ERR_DISK_IO;
    }

    // check if another file already has the new name
    int currentInode = superblock[4];

    while (currentInode != 0) {
        unsigned char block[BLOCKSIZE];

        if (readBlock(mounted_disk, currentInode, block) < 0) {
            return TFS_ERR_DISK_IO;
        }

        if (currentInode != inodeBlockNum &&
            block[4] == newNameLen &&
            memcmp(&block[5], newName, newNameLen) == 0) {
            printf("Error: Filename already exists.\n");
            return TFS_ERR_INVALID_NAME;
        }

        currentInode = block[2];
    }

    unsigned char inodeBuf[BLOCKSIZE];

    if (readBlock(mounted_disk, inodeBlockNum, inodeBuf) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    inodeBuf[4] = (unsigned char)newNameLen;
    memset(&inodeBuf[5], 0, 10);
    memcpy(&inodeBuf[5], newName, newNameLen);

    if (writeBlock(mounted_disk, inodeBlockNum, inodeBuf) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    return 0;
}

int tfs_readdir(void){

    if (mounted == 0) {
        printf("Error: Filesystem is not mounted.\n");
        return TFS_ERR_NOT_MOUNTED;
    }

    int numBlocks = disk_size / BLOCKSIZE;

    for (int i = 1; i < numBlocks; i++) {
        unsigned char block[BLOCKSIZE];

        if (readBlock(mounted_disk, i, block) < 0) {
            printf("Error: Failed to read block.\n");
            return TFS_ERR_DISK_IO;
        }

        if (block[0] == INODE) {
            int nameLen = block[4];

            if (nameLen < 1 || nameLen > 10) {
                return TFS_ERR_INVALID_NAME;
            }

            char name[11]; // 10 characters + null terminator

            memset(name, 0, sizeof(name));
            memcpy(name, &block[5], nameLen);

            printf("%s\n", name);
        }
    }

    return 0;
}
