/*
 * DistFS - Logging implementation
 */

#include "dfs_types.h"
#include "dfs_log.h"

#include <errno.h>
#include <fuse.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

FILE* dfs_log_init(void)
{
    FILE* fp = fopen("distfs.log", "w");
    if (!fp) {
        perror("Failed to open log file");
        exit(EXIT_FAILURE);
    }
    setvbuf(fp, NULL, _IOLBF, 0);
    return fp;
}

void dfs_log(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vfprintf(DFS_CTX->log_fp, fmt, args);
    va_end(args);
}

int dfs_log_err(const char* fn_name)
{
    int saved = -errno;
    dfs_log("    ERR %s: %s\n", fn_name, strerror(errno));
    return saved;
}

int dfs_log_syscall(const char* fn_name, int ret_val, int min_ok)
{
    dfs_log("    %s => %d\n", fn_name, ret_val);
    if (ret_val < min_ok) {
        dfs_log_err(fn_name);
        ret_val = -errno;
    }
    return ret_val;
}

void dfs_log_conn(struct fuse_conn_info* ci)
{
    dfs_log("  conn_info:\n");
    LOG_FIELD(ci, proto_major, %d, );
    LOG_FIELD(ci, proto_minor, %d, );
    LOG_FIELD(ci, async_read, %d, );
    LOG_FIELD(ci, max_write, %d, );
    LOG_FIELD(ci, max_readahead, %d, );
}

void dfs_log_fi(struct fuse_file_info* fi)
{
    dfs_log("  file_info:\n");
    LOG_FIELD(fi, flags, 0x%08x, );
    LOG_FIELD(fi, fh, 0x%016llx, );
}

void dfs_log_ctx(struct fuse_context* ctx)
{
    dfs_log("  fuse_ctx:\n");
    LOG_FIELD(ctx, uid, %d, );
    LOG_FIELD(ctx, gid, %d, );
    LOG_FIELD(ctx, pid, %d, );
    dfs_log("    root = %s\n", ((struct dfs_context*)ctx->private_data)->root_path);
}

void dfs_log_stat(struct stat* st)
{
    dfs_log("  stat:\n");
    LOG_FIELD(st, st_dev, %lld, );
    LOG_FIELD(st, st_ino, %lld, );
    LOG_FIELD(st, st_mode, 0%o, );
    LOG_FIELD(st, st_nlink, %d, );
    LOG_FIELD(st, st_size, %lld, );
}

void dfs_log_statvfs(struct statvfs* sv)
{
    dfs_log("  statvfs:\n");
    LOG_FIELD(sv, f_bsize, %ld, );
    LOG_FIELD(sv, f_blocks, %lld, );
    LOG_FIELD(sv, f_bfree, %lld, );
}

void dfs_log_utime(struct utimbuf* ub)
{
    dfs_log("  utimbuf:\n");
    LOG_FIELD(ub, actime, 0x%08lx, );
    LOG_FIELD(ub, modtime, 0x%08lx, );
}

