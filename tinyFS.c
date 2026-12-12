#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "libDisk.h"
#include "tinyFS.h"
#include "tinyFS_errno.h"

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


    disk_size = nBytes;
    numBlocks = nBytes / BLOCKSIZE;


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

    char buffer[BLOCKSIZE];

    if (readBlock(disk_f, 0, buffer)< 0){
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
	    printf("Error closing disk: %s\n", diskname);
	    return TFS_ERR_DISK_IO;
    }

    free(RT);
    RT = NULL;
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
    return TFS_ERR_INVALID_NAME; // empty name or longer than 10 characters
}

	unsigned char buffer[BLOCKSIZE];

	if (readBlock(mounted_disk, 0,  buffer) < 0){
		printf("Error: Failed to read superblock.\n");
		return TFS_ERR_DISK_IO;
	}

	int root_inode = buffer[2];

	int current_inode = root_inode;
	int inodeNum = -1;


	while (current_inode != 0){
	unsigned char inode_buffer[BLOCKSIZE];

	if (readBlock(mounted_disk, current_inode, inode_buffer) < 0){
                printf("Error: Failed to read inode block.\n");
                return TFS_ERR_DISK_IO;
        }

	int len = inode_buffer[4];
	
	if (strlen(name) == len && memcmp(&inode_buffer[5],name, len)== 0){
		inodeNum = current_inode;
		break;
	}
    current_inode = inode_buffer[2];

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
    			printf("Error: Failed to allocate memory for resource table.\n");
    			return TFS_ERR_NO_SPACE;
			}

		RT = temp;

		RT[tableSize].inUse = 1;
		RT[tableSize].inode = inodeNum;
		RT[tableSize].filePointer = 0;
		tableSize++;

		return tableSize - 1;
	}else{
			
		int freeBlock = buffer[2];

		unsigned char free_buffer[BLOCKSIZE];
		
		if (readBlock(mounted_disk, FREE_BLOCK, free_buffer) < 0){
                        printf("Error: Failed to read free block.\n");
                        return TFS_ERR_DISK_IO;
                }
        
		
	    int len = free_buffer[2];
	
	    if (strlen(name) == len && memcmp(&free_buffer[3],name, len)== 0){
		    inodeNum = current_inode;
            for (int i = 0; i < tableSize; i++) {
 		        if (RT[i].inUse == 0) {
        		    RT[i].inUse = 1;
        		    RT[i].inode = inodeNum;
        		    RT[i].filePointer = 0;
       			    return i;
    			}
            }
    
		}
		ResourceTableEntry *temp = realloc(RT, (tableSize + 1) * sizeof(ResourceTableEntry));

		if (temp == NULL) {
    			printf("Error: Failed to allocate memory for resource table.\n");
    			return TFS_ERR_NO_SPACE;
			}

		RT = temp;

		RT[tableSize].inUse = 1;
		RT[tableSize].inode = inodeNum;
		RT[tableSize].filePointer = 0;
	
		tableSize++;

		return tableSize - 1;
    }
    
    
}

int tfs_closeFile(fileDescriptor FD){
    if (RT == NULL ||FD < 0 || FD >= tableSize || RT[FD].inUse == 0) {
        printf("Error: Invalid file descriptor.\n");
        return TFS_ERR_BAD_FD;
    }

    RT[FD].inUse = 0;
    RT[FD].inode = -1;
    RT[FD].filePointer = 0;

    return 0;
}

int tfs_writeFile(fileDescriptor FD,char *buffer, int size){
    if (FD < 0 || FD >= tableSize || RT[FD].inUse == 0 || buffer == NULL || mounted == 0) {
        printf("Error: Invalid file descriptor or buffer.\n");
        return TFS_ERR_BAD_FD;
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
    int currentExtent = inode_buffer[2];


    while (currExtent != 0) {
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
        currExtent =  nextExtent;
    }
    inodeBuf[2] = 0;

    int zeroSize = 0;

    memcpy(&inodeBuf[INODE_SIZE_OFFSET], &zeroSize, sizeof(int));

    if (writeBlock(mounted_disk, inodeNum, inodeBuf) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }


    int firstExtent = 0;
    int prevExtent = -1;


    unsigned char prevBuf[BLOCKSIZE];
    int bytesWritten = 0;

    while (bytesWritten < size) {
        int currExtent = (unsigned char)superblock[2];
        if (currExtent == 0) {
            // Out of free blocks on disk
            printf("Error: Out of free blocks on disk.\n");
            return TFS_ERR_DISK_FULL;
        }

        unsigned char currBuf[BLOCKSIZE];

        if (readBlock(mounted_disk, currExtent, currBuf) < 0) {
            printf("Error: Failed to read file extent.\n");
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
        
        if( writeBlock(mounted_disk, currExtent, currBuf)< 0){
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

    unsigned char inodeBuf[BLOCKSIZE];
    if (readBlock(mounted_disk, inodeNum, inodeBuf) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    inodeBuf[INODE_FIRST_EXTENT_BYTE] = firstExtent;
    memcpy(&inodeBuf[INODE_SIZE_OFFSET], &size, sizeof(int));
    if (writeBlock(mounted_disk, inodeNum, inodeBuf) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    if (writeBlock(mounted_disk, 0, superblock) < 0) {
        printf("Error: Failed to write superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    RT[FD].filePointer = 0;

    return 0;
     
}



int tfs_deleteFile(fileDescriptor FD){
    if (FD < 0 || FD >= tableSize || RT[FD].inUse == 0) {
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

    int currentBlock = inode_buffer[2];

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
        currentBlock =  nextBlock;
    }

    memset(inode_buffer, 0, BLOCKSIZE);
    inode_buffer[0] = FREE_BLOCK;
    inode_buffer[1] = MAGIC_NUMBER;
    inode_buffer[2] = superblock[2];


    if (writeBlock(mounted_disk, inodeNum, inode_buffer) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    RT[FD].inUse = 0;
    RT[FD].inode = -1;
    RT[FD].filePointer = 0;

    return 0;
}

int tfs_readByte(fileDescriptor FD, char *buffer){
     if ( FD < 0 || FD >= tableSize || RT[FD].inUse == 0 || buffer == NULL || mounted == 0) {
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
        return -1;
    }
    char block[BLOCKSIZE];

    if (readBlock(mounted_disk, &inodeBuf[INODE_FIRST_EXTENT_BYTE], block) < 0) {
        printf("Error: Failed to read file extent.\n");
        return TFS_ERR_DISK_IO;
    }

    *buffer = block[FP];
    RT[FD].filePointer++;
    return 0;
}


int tfs_seek(fileDescriptor FD, int offset){

    if (FD < 0 || FD >= tableSize || RT[FD].inUse == 0 || mounted == 0) {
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

    if (offset < 0 || offset >= fileSize) {
        printf("Error: Invalid offset.\n");
        return TFS_ERR_INVALID_PARAMS;
    }

    RT[FD].filePointer = offset;
    return 0;
}

void tfs_displayFragments(){

    if (mounted == 0) {
        printf("Error: Filesystem is not mounted.\n");
        return TFS_ERR_NOT_MOUNTED;
    }
    
    unsigned char block[BLOCKSIZE];

    if (readBlock(mounted_disk, 0, block) < 0) {
        printf("Error: Failed to read superblock.\n");
        return TFS_ERR_DISK_IO;
    }

    int currentBlock = block[2];

    int *list = NULL;
    int count = 0;

    while (currentBlock != 0) {

        unsigned char block[BLOCKSIZE];
        
        if (readBlock(mounted_disk, currentBlock, block) < 0) {
            free(list);
            printf("Error: Failed to read block.\n");
            return TFS_ERR_DISK_IO;
        }

        int nextBlock = block[2];

        int entry = (currBuf[0] == FREE_BLOCK) ? 0 : 1;
        
        
        int *temp = realloc(list, (count + 1) * sizeof(int));
        if (temp == NULL) {
            free(list);
            printf("Error: Failed to allocate memory for fragmentation list.\n");
            return TFS_ERR_DISK_IO;
        }   
        list = temp;
        list[count++] = entry;

        currentBlock = nextBlock;
    }
    printf("Fragmentation List: ");
    for (int i = 0; i < count; i++) {
        printf("%d ", list[i]);
    }
    printf("\n");
    free(list);
}

void tfs_defrag(){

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

        int nextBlock = block[2];
        if (block[0] == FREE_BLOCK) {

            for (int j = nextBlock; j < numBlocks; j++) {
                unsigned char nextBuf[BLOCKSIZE];

                if (readBlock(mounted_disk, j, nextBuf) < 0) {
                    printf("Error: Failed to read block.\n");
                    return TFS_ERR_DISK_IO;
                }

                if (nextBuf[0] != FREE_BLOCK) {
                    if (writeBlock(mounted_disk, i, nextBuf) < 0) {
                        printf("Error: Failed to write block.\n");
                        return TFS_ERR_DISK_IO;
                    }

                    memset(nextBuf, 0, BLOCKSIZE);
                    nextBuf[0] = FREE_BLOCK;
                    nextBuf[1] = MAGIC_NUMBER;
                    nextBuf[2] = block[2];

                    if (writeBlock(mounted_disk, j, nextBuf) < 0) {
                        printf("Error: Failed to write block.\n");
                        return TFS_ERR_DISK_IO;
                    }
                    break;
                }
            }
        }
    }
}


void tfs_rename(fileDescriptor FD, char* newName) /* Renames a file. New name
should be passed in. File has to be open. */

{
    if (FD < 0 || FD >= tableSize || RT[FD].inUse == 0 || newName == NULL || mounted == 0) {
        printf("Error: Invalid parameters for tfs_rename.\n");
        return TFS_ERR_INVALID_PARAMS;
    }

    size_t newNameLen = strlen(newName);
    if (newNameLen == 0 || newNameLen > 10) {
        printf("Error: Invalid new name length.\n");
        return TFS_ERR_INVALID_PARAMS;
    }

    int inodeBlockNum = RT[FD].inode;
    unsigned char inodeBuf[BLOCKSIZE];

    if (readBlock(mounted_disk, inodeBlockNum, inodeBuf) < 0) {
        printf("Error: Failed to read inode block.\n");
        return TFS_ERR_DISK_IO;
    }

    inodeBuf[4] = (unsigned char)newNameLen
    memset(&inodeBuf[5], 0, 10);
    memcpy(&inodeBuf[5], newName, newNameLen);

    if (writeBlock(mounted_disk, inodeBlockNum, inodeBuf) < 0) {
        printf("Error: Failed to write inode block.\n");
        return TFS_ERR_DISK_IO;
    }
}

/* lists all the files and directories on the disk, print the
list to stdout -- Note: if you don’t have hierarchical directories, this
just reads the root directory aka “all files” */
void tfs_readdir() {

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
            char name[11]; // 10 characters + null terminator
            memset(name, 0, sizeof(name));
            memcpy(name, &block[5], nameLen);
            printf("%s\n", name);
        }
    }
}




