#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tinyFS.h"
#include "tinyFS_errno.h"

// check if a function returned an error
void checkResult(int result)
{
    if (result < 0) {
        printf("Error code: %d\n", result);
        exit(EXIT_FAILURE);
    }
}

int main(void)
{
    printf("Creating TinyFS disk...\n");
    checkResult(tfs_mkfs(DEFAULT_DISK_NAME, DEFAULT_DISK_SIZE));

    printf("Mounting disk...\n");
    checkResult(tfs_mount(DEFAULT_DISK_NAME));

    // create three files
    printf("\nCreating three files...\n");

    fileDescriptor fd1 = tfs_openFile("file1");
    checkResult(fd1);

    fileDescriptor fd2 = tfs_openFile("file2");
    checkResult(fd2);

    fileDescriptor fd3 = tfs_openFile("file3");
    checkResult(fd3);

    // write data to the files
    char data1[] = "Hello from file1!";
    char data2[] = "Hello from file2!";

    // create data that spans multiple file extents
    char data3[600];

    for (int i = 0; i < 600; i++) {
        data3[i] = 'A' + (i % 26);
    }

    printf("\nWriting data to the files...\n");

    checkResult(tfs_writeFile(fd1, data1, strlen(data1)));
    checkResult(tfs_writeFile(fd2, data2, strlen(data2)));
    checkResult(tfs_writeFile(fd3, data3, sizeof(data3)));

    // display all files on the disk
    printf("\nCurrent files:\n");
    checkResult(tfs_readdir());

    // read all bytes from file1
    printf("\nReading file1:\n");

    char byte;

    for (int i = 0; i < strlen(data1); i++) {
        checkResult(tfs_readByte(fd1, &byte));
        printf("%c", byte);
    }

    printf("\n");

    // test seeking within a file
    printf("\nSeeking to position 6 in file1...\n");

    checkResult(tfs_seek(fd1, 6));
    checkResult(tfs_readByte(fd1, &byte));

    printf("Byte at position 6: %c\n", byte);

    // test reading across multiple extents
    printf("\nTesting file3 across multiple extents...\n");

    checkResult(tfs_seek(fd3, 0));

    for (int i = 0; i < 600; i++) {
        checkResult(tfs_readByte(fd3, &byte));

        if (byte != data3[i]) {
            printf("Error: File content does not match.\n");
            return EXIT_FAILURE;
        }
    }

    printf("All 600 bytes match the original data.\n");

    // test reading at the end of a file
    if (tfs_readByte(fd3, &byte) >= 0) {
        printf("Error: Read past the end of the file.\n");
        return EXIT_FAILURE;
    }

    printf("End of file correctly detected.\n");

    // close and reopen file1
    printf("\nClosing and reopening file1...\n");

    checkResult(tfs_closeFile(fd1));

    fd1 = tfs_openFile("file1");
    checkResult(fd1);

    checkResult(tfs_readByte(fd1, &byte));
    printf("First byte after reopening: %c\n", byte);

    // rename file1
    printf("\nRenaming file1 to renamed1...\n");

    checkResult(tfs_rename(fd1, "renamed1"));

    printf("Updated directory:\n");
    checkResult(tfs_readdir());

    // show the disk before deleting a file
    printf("\nFragmentation before deletion:\n");
    checkResult(tfs_displayFragments());

    // delete file2 to create fragmentation
    printf("\nDeleting file2...\n");
    checkResult(tfs_deleteFile(fd2));

    printf("Updated directory:\n");
    checkResult(tfs_readdir());

    printf("\nFragmentation after deletion:\n");
    checkResult(tfs_displayFragments());

    // defragment the disk
    printf("\nDefragmenting disk...\n");
    checkResult(tfs_defrag());

    printf("Fragmentation after defragmentation:\n");
    checkResult(tfs_displayFragments());

    // verify that defragmentation preserved file3
    printf("\nVerifying file3 after defragmentation...\n");

    checkResult(tfs_seek(fd3, 0));

    for (int i = 0; i < 600; i++) {
        checkResult(tfs_readByte(fd3, &byte));

        if (byte != data3[i]) {
            printf("Error: Data corrupted during defragmentation.\n");
            return EXIT_FAILURE;
        }
    }

    printf("All 600 bytes are still correct.\n");

    // test overwriting an existing file
    printf("\nOverwriting renamed1...\n");

    char newData[] = "New content!";

    checkResult(tfs_writeFile(fd1, newData, strlen(newData)));

    for (int i = 0; i < strlen(newData); i++) {
        checkResult(tfs_readByte(fd1, &byte));

        if (byte != newData[i]) {
            printf("Error: Overwritten content is incorrect.\n");
            return EXIT_FAILURE;
        }
    }

    if (tfs_readByte(fd1, &byte) >= 0) {
        printf("Error: Previous file content still exists.\n");
        return EXIT_FAILURE;
    }

    printf("File successfully overwritten.\n");

    // close the remaining files
    printf("\nClosing remaining files...\n");

    checkResult(tfs_closeFile(fd1));
    checkResult(tfs_closeFile(fd3));

    // unmount the file system
    printf("\nUnmounting disk...\n");
    checkResult(tfs_unmount());

    // remount to verify persistence
    printf("\nRemounting disk...\n");
    checkResult(tfs_mount(DEFAULT_DISK_NAME));

    printf("Files remaining on disk:\n");
    checkResult(tfs_readdir());

    fd3 = tfs_openFile("file3");
    checkResult(fd3);

    // verify that the data persisted
    for (int i = 0; i < 600; i++) {
        checkResult(tfs_readByte(fd3, &byte));

        if (byte != data3[i]) {
            printf("Error: File data was not preserved.\n");
            return EXIT_FAILURE;
        }
    }

    printf("File data successfully preserved after remounting.\n");

    checkResult(tfs_closeFile(fd3));
    checkResult(tfs_unmount());

    printf("\nAll demo tests completed successfully.\n");

    return 0;
}