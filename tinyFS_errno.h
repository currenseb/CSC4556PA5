#ifndef TINYFS_ERRNO_H
#define TINYFS_ERRNO_H

/* Unified negative error codes for libDisk and TinyFS interfaces.
 * All error values are strictly negative (< 0).
 */
#define TFS_ERR_GENERIC         -1
#define TFS_ERR_NOT_MOUNTED     -2
#define TFS_ERR_ALREADY_MOUNTED -3
#define TFS_ERR_INVALID_ARG     -4
#define TFS_ERR_INVALID_NAME    -5
#define TFS_ERR_BAD_FD          -6
#define TFS_ERR_NO_SPACE        -7
#define TFS_ERR_DISK_IO         -8
#define TFS_ERR_CORRUPT_FS      -9
#define TFS_ERR_EOF             -10
#define TFS_ERR_NO_TABLE_SPACE  -11
#define TFS_ERR_DISK_FULL       -12
#define TFS_ERR_INVALID_PARAMS  -13

#endif /* TINYFS_ERRNO_H */