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

int tfs_mount(char *diskname){
    
    if (mounted == 1){
	if (tfs_unmount()< 0){
		return -1;
	}	    
    disk_f = openDisk(filename, 0);

    if (disk < 0) {
        return -1;
    }

    char buffer[BLOCKSIZE];

    if (readBlock(disk_f, 0, buffer)< 0){
	closeDisk(disk_f);
	return -1;
    }

    if (buffer[1] != MAGIC_NUMBER){
	closeDisk(disk_f);
        return -1;
    }

    mounted = 1;
    mounted_disk = disk_f;
    return 0;
}

int tfs_unmount(void){
    if (mounted == 0){
	return -1;
    }
    if (closeDisk(mounted_disk) < 0){
	return -1;
    
    }

    mounhted_disk = -1;
    mounted = 0;

    return 0;
}


fileDescriptor tfs_openFile(char *name){
	
	if (mounted == 0){
		return -1;
	}

	if (name == NULL){
		return -1;
	}

	unsigned char buffer[BLOCKSIZE];

	if (readBlock(mounted_disk, SUPERBLOCK, buffer) < 0){
		return -1;
	}

	int root_inode = buffer[4];

	int current_inode = root_inode;
	int inodeNum = -1;


	while (current_inode != 0){
	unsigned char inode_buffer[BLOCKSIZE];

	if (readBlock(mounted_disk, INODE, inode_buffer) < 0){
                return -1;
        }

	int len = inode_buffer[4];
	
	if (strlen(name) == len && memcmp(&inode_buffer[5],name, len)== 0){
		inodeNum = current_inode;
		break;
	
	}

	}
	if (inodeNum != -1){
		for (int i = 0; i < tableSize; i++) {
 		   if (RT[i].inUse == 0) {
        		RT[i].inUse = 1;
        		RT[i].inode = inodeNum;
        		RT[i].filePointer = 0;

       			 return i;
    			}
		}
		ResourceTableEntry *temp = realloc(RT, (tableSize + 1) * sizeof(ResourceTableEntry));

		if (temp == NULL) {
    			return -1;
			}

		RT = temp;

		RT[tableSize].inUse = 1;
		RT[tableSize].inode = inodeNum;
		RT[tableSize].filePointer = 0;
	
		tableSize++;

		return tableSize - 1;
	}else{
			
		int freeBlock = buffer[5];

		unsigned char free_buffer[BLOCKSIZE];
		
		if (readBlock(mounted_disk, FREE_BLOCK, free_buffer) < 0){
                        return -1;
                }

		

		
	}



			
	


	








}
