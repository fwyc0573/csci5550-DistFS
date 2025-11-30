/*
 * DistFS - Distributed File System
 * Logging interface
 */

#ifndef DFS_LOG_H
#define DFS_LOG_H

#include <stdio.h>
#include <fuse.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <utime.h>

/* Macro to log struct fields */
#define LOG_FIELD(st, fld, fmt, cast) \
    dfs_log("    " #fld " = " #fmt "\n", cast st->fld)

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize logging - returns file pointer */
FILE* dfs_log_init(void);

/* Write formatted log message */
void dfs_log(const char* fmt, ...);

/* Log error and return -errno */
int dfs_log_err(const char* fn_name);

/* Log system call result */
int dfs_log_syscall(const char* fn_name, int ret_val, int min_ok);

/* Log various FUSE structures */
void dfs_log_conn(struct fuse_conn_info* ci);
void dfs_log_fi(struct fuse_file_info* fi);
void dfs_log_ctx(struct fuse_context* ctx);
void dfs_log_stat(struct stat* st);
void dfs_log_statvfs(struct statvfs* sv);
void dfs_log_utime(struct utimbuf* ub);

#ifdef __cplusplus
}
#endif

#endif /* DFS_LOG_H */

