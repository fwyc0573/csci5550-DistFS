/*
 * DistFS - FUSE Client Main
 * Distributed file system with erasure coding support
 */

extern "C"
{
#include "dfs_types.h"
#include "dfs_log.h"
}

#include "dfs_common.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fuse.h>
#include <libgen.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <utime.h>

#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>

#ifdef HAVE_SYS_XATTR_H
#include <sys/xattr.h>
#endif

/* Global storage node connections */
static int g_storage_handles[CLUSTER_SIZE];
static const char *g_node_addrs[CLUSTER_SIZE];
static int g_node_ports[CLUSTER_SIZE];

/* Mutex to serialize remote operations */
static std::mutex g_remote_mutex;

/* Connect to a storage node */
static int connect_node(const char *addr, int port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
        perror("socket");
        return -1;
    }

    struct sockaddr_in srv;
    memset(&srv, 0, sizeof(srv));
    srv.sin_family = AF_INET;
    srv.sin_port = htons(port);

    if (inet_pton(AF_INET, addr, &srv.sin_addr) <= 0)
    {
        perror("inet_pton");
        close(fd);
        return -1;
    }

    if (connect(fd, (struct sockaddr *)&srv, sizeof(srv)) < 0)
    {
        perror("connect");
        close(fd);
        return -1;
    }

    /* Set socket options - longer timeout for large file transfers */
    struct timeval tv = {30, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    int flag = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(int));

    return fd;
}

/* Reconnect to a storage node if connection is broken */
static bool reconnect_node(int node_idx)
{
    if (g_storage_handles[node_idx] >= 0)
    {
        close(g_storage_handles[node_idx]);
    }
    dfs_log("Reconnecting to node %d (%s:%d)\n", node_idx, g_node_addrs[node_idx], g_node_ports[node_idx]);
    g_storage_handles[node_idx] = connect_node(g_node_addrs[node_idx], g_node_ports[node_idx]);
    return g_storage_handles[node_idx] >= 0;
}

/* Send data over socket with reconnect on failure */
static bool tx_data_node(int node_idx, const char *data, size_t len)
{
    int fd = g_storage_handles[node_idx];
    size_t sent = 0;
    while (sent < len)
    {
        ssize_t n = write(fd, data + sent, len - sent);
        if (n <= 0)
        {
            dfs_log("tx_data: write failed fd=%d, trying reconnect\n", fd);
            if (!reconnect_node(node_idx))
            {
                dfs_log("tx_data: reconnect failed for node %d\n", node_idx);
                return false;
            }
            fd = g_storage_handles[node_idx];
            /* Retry sending from the beginning after reconnect */
            sent = 0;
            n = write(fd, data + sent, len - sent);
            if (n <= 0)
            {
                dfs_log("tx_data: write failed after reconnect\n");
                return false;
            }
        }
        sent += n;
    }
    return true;
}

/* Send data over socket (legacy, no reconnect) */
static bool tx_data(int fd, const char *data, size_t len)
{
    size_t sent = 0;
    while (sent < len)
    {
        ssize_t n = write(fd, data + sent, len - sent);
        if (n <= 0)
        {
            dfs_log("tx_data: write failed fd=%d\n", fd);
            return false;
        }
        sent += n;
    }
    return true;
}

/* Receive data from socket */
static ssize_t rx_data(int fd, char *buf, size_t len)
{
    size_t got = 0;
    while (got < len)
    {
        ssize_t n = read(fd, buf + got, len - got);
        if (n == -1)
        {
            dfs_log("rx_data: read error fd=%d\n", fd);
            return -1;
        }
        if (n == 0)
            break;
        got += n;
    }
    return got;
}

/* Drain pending data from socket */
static void drain_socket(int fd)
{
    int avail = 0;
    if (ioctl(fd, FIONREAD, &avail) == 0 && avail > 0)
    {
        char tmp[avail];
        ssize_t r = read(fd, tmp, avail);
        (void)r;
    }
}

/* Calculate chunk size for data striping */
static inline size_t chunk_size(size_t total)
{
    return CALC_CHUNK_SIZE(total, DATA_NODES);
}

/* Compute full path from FUSE relative path */
static void full_path(char out[PATH_MAX], const char *path)
{
    strcpy(out, DFS_CTX->root_path);
    strncat(out, path, PATH_MAX - strlen(out) - 1);
    dfs_log("  fullpath: root=%s path=%s => %s\n", DFS_CTX->root_path, path, out);
}

/*-------------------------------------------------------------------
 * Remote Read: Fetch file from distributed storage nodes
 * Supports fault tolerance - can recover from 1 node failure
 *-------------------------------------------------------------------*/
static int remote_fetch(uint64_t fh, const char *path, char *buf, size_t size, off_t off)
{
    std::lock_guard<std::mutex> lock(g_remote_mutex);

    int i;
    for (i = 0; i < CLUSTER_SIZE; i++)
    {
        drain_socket(g_storage_handles[i]);
    }

    dfs_log("\nremote_fetch(path=%s, size=%zu, off=%ld)\n", path, size, off);

    int path_len = strlen(path);
    long loff = (long)off;
    long req_size = (long)size; /* Send original size, not chunk size */
    long chunk_sz = (long)chunk_size(size);

    /* Build request packet: cmd | offset | req_size | path_len | path */
    int req_sz = sizeof(int) + 2 * sizeof(long) + sizeof(int) + path_len;
    char req_buf[req_sz];
    memset(req_buf, 0, req_sz);

    int cmd = CMD_FETCH;
    memcpy(req_buf, &cmd, sizeof(int));
    memcpy(req_buf + sizeof(int), &loff, sizeof(long));
    memcpy(req_buf + sizeof(int) + sizeof(long), &req_size, sizeof(long));
    memcpy(req_buf + sizeof(int) + 2 * sizeof(long), &path_len, sizeof(int));
    memcpy(req_buf + 2 * sizeof(int) + 2 * sizeof(long), path, path_len);

    /* Send request to all nodes with reconnect support */
    int failed_node = -1;
    for (i = 0; i < CLUSTER_SIZE; i++)
    {
        if (!tx_data_node(i, req_buf, req_sz))
        {
            dfs_log("remote_fetch: node %d send failed\n", i);
            failed_node = i;
        }
    }

    /* Receive data from nodes - use heap allocation for large buffers */
    char **node_data = new char *[CLUSTER_SIZE];
    size_t node_alloc[CLUSTER_SIZE] = {0};
    for (i = 0; i < CLUSTER_SIZE; i++)
    {
        node_data[i] = nullptr; /* Will allocate after receiving header */
    }
    int node_len[CLUSTER_SIZE] = {0};
    int max_chunk = 0;

    for (i = 0; i < CLUSTER_SIZE; i++)
    {
        char hdr_buf[2 * sizeof(int)];

        /* Read response header: status | data_len */
        ssize_t rx = rx_data(g_storage_handles[i], hdr_buf, 2 * sizeof(int));
        if (rx <= 0)
        {
            dfs_log("remote_fetch: node %d recv header failed\n", i);
            failed_node = i;
            continue;
        }

        int status, data_len;
        memcpy(&status, hdr_buf, sizeof(int));
        memcpy(&data_len, hdr_buf + sizeof(int), sizeof(int));

        dfs_log("remote_fetch: node %d status=%d len=%d\n", i, status, data_len);

        if (status == RESP_OK && data_len > 0)
        {
            /* Allocate buffer for this node's data */
            node_data[i] = new char[data_len]();
            node_alloc[i] = data_len;

            /* Receive data in chunks to handle large transfers */
            int received = 0;
            while (received < data_len)
            {
                int to_recv = data_len - received;
                if (to_recv > NET_BUF_CAP)
                    to_recv = NET_BUF_CAP;
                rx = rx_data(g_storage_handles[i], node_data[i] + received, to_recv);
                if (rx <= 0)
                    break;
                received += rx;
            }
            if (received == data_len)
            {
                node_len[i] = data_len;
                if (max_chunk < data_len)
                    max_chunk = data_len;
            }
            else
            {
                dfs_log("remote_fetch: node %d incomplete recv %d/%d\n", i, received, data_len);
                failed_node = i;
            }
        }
        else
        {
            failed_node = i;
        }
    }

    /* Recover missing data if a data node failed (not parity node) */
    if (failed_node >= 0 && failed_node < DATA_NODES && max_chunk > 0)
    {
        dfs_log("remote_fetch: recovering node %d via XOR\n", failed_node);

        /* Allocate buffer for recovered data if not already allocated */
        if (node_data[failed_node] == nullptr)
        {
            node_data[failed_node] = new char[max_chunk]();
            node_alloc[failed_node] = max_chunk;
        }
        else if (node_alloc[failed_node] < (size_t)max_chunk)
        {
            delete[] node_data[failed_node];
            node_data[failed_node] = new char[max_chunk]();
            node_alloc[failed_node] = max_chunk;
        }

        for (i = 0; i < max_chunk; i++)
        {
            /* XOR other available nodes to recover */
            char recovered = 0;
            for (int j = 0; j < CLUSTER_SIZE; j++)
            {
                if (j != failed_node && node_data[j] != nullptr && i < node_len[j])
                {
                    recovered ^= node_data[j][i];
                }
            }
            node_data[failed_node][i] = recovered;
        }
        /* Update node_len for the recovered node */
        node_len[failed_node] = max_chunk;
    }

    /* Combine data chunks into result buffer
     * Data is stored in interleaved fashion:
     * - Each write of W bytes creates W/DATA_NODES bytes per node
     * - With big_writes, FUSE passes FUSE_WRITE_SIZE (128KB) per write
     * - Each node stores NODE_CHUNK_SIZE (64KB) per write
     * - We need to interleave the chunks from each node
     *
     * IMPORTANT: The storage node returns data starting from the chunk boundary,
     * not from the requested offset. We need to calculate the offset within the
     * chunk and skip that many bytes when copying to the output buffer.
     */
    if (max_chunk > 0)
    {
        /* Determine the write chunk size per node (NODE_CHUNK_SIZE with big_writes) */
        /* This is the granularity at which data was written to each node */
        size_t write_chunk = NODE_CHUNK_SIZE; /* 64KB per node with big_writes optimization */
        size_t num_chunks = max_chunk / write_chunk;
        if (num_chunks == 0)
            num_chunks = 1;

        char *combined = new char[max_chunk * DATA_NODES]();
        size_t out_pos = 0;

        for (size_t c = 0; c < num_chunks; c++)
        {
            for (i = 0; i < DATA_NODES; i++)
            {
                size_t src_off = c * write_chunk;
                size_t copy_len = write_chunk;
                if (src_off + copy_len > (size_t)node_len[i])
                    copy_len = (node_len[i] > (int)src_off) ? node_len[i] - src_off : 0;
                if (copy_len > 0)
                {
                    memcpy(combined + out_pos, node_data[i] + src_off, copy_len);
                    out_pos += copy_len;
                }
            }
        }

        /* Calculate offset within the retrieved data
         * Storage returns data starting from chunk boundary (aligned to FUSE_WRITE_SIZE)
         * We need to skip to the actual requested offset within that data
         */
        size_t chunk_boundary = (off / FUSE_WRITE_SIZE) * FUSE_WRITE_SIZE;
        size_t offset_in_chunk = off - chunk_boundary;

        dfs_log("remote_fetch: off=%ld chunk_boundary=%zu offset_in_chunk=%zu out_pos=%zu\n",
                off, chunk_boundary, offset_in_chunk, out_pos);

        /* Copy from the correct offset within combined data */
        if (offset_in_chunk + size <= out_pos)
        {
            memcpy(buf, combined + offset_in_chunk, size);
        }
        else if (offset_in_chunk < out_pos)
        {
            /* Partial data available */
            memcpy(buf, combined + offset_in_chunk, out_pos - offset_in_chunk);
        }
        delete[] combined;
    }

    /* Cleanup */
    for (i = 0; i < CLUSTER_SIZE; i++)
    {
        if (node_data[i] != nullptr)
            delete[] node_data[i];
    }
    delete[] node_data;

    return size;
}

/*-------------------------------------------------------------------
 * Remote Write: Store file to distributed storage nodes with parity
 *-------------------------------------------------------------------*/
static int remote_store(uint64_t fh, const char *path, const char *buf, size_t size, off_t off)
{
    std::lock_guard<std::mutex> lock(g_remote_mutex);

    dfs_log("\nremote_store(path=%s, size=%zu, off=%ld)\n", path, size, off);

    int path_len = strlen(path);
    long loff = (long)off;
    long chunk_sz = (long)chunk_size(size);

    /* Use heap allocation for large buffers */
    int pkt_sz = 2 * sizeof(int) + path_len + 2 * sizeof(long) + chunk_sz;
    char *pkt_buf = new char[pkt_sz]();

    /* Send data chunks to data nodes */
    for (int i = 0; i < DATA_NODES; i++)
    {
        memset(pkt_buf, 0, pkt_sz);

        int cmd = CMD_STORE;
        memcpy(pkt_buf, &cmd, sizeof(int));
        memcpy(pkt_buf + sizeof(int), &path_len, sizeof(int));
        memcpy(pkt_buf + 2 * sizeof(int), path, path_len);
        memcpy(pkt_buf + 2 * sizeof(int) + path_len, &loff, sizeof(long));
        memcpy(pkt_buf + 2 * sizeof(int) + path_len + sizeof(long), &chunk_sz, sizeof(long));
        memcpy(pkt_buf + 2 * sizeof(int) + path_len + 2 * sizeof(long), buf + i * chunk_sz, chunk_sz);

        dfs_log("remote_store: sending chunk %d to node %d\n", i, i);
        tx_data_node(i, pkt_buf, pkt_sz);

        /* Wait for ACK */
        char ack[sizeof(int)];
        rx_data(g_storage_handles[i], ack, sizeof(int));
        int status;
        memcpy(&status, ack, sizeof(int));
        dfs_log("remote_store: node %d ack=%d\n", i, status);
    }

    /* Compute parity (XOR of all data chunks) using heap allocation */
    char *padded = new char[chunk_sz * DATA_NODES]();
    memcpy(padded, buf, size);

    char *parity = new char[chunk_sz]();
    for (size_t j = 0; j < (size_t)chunk_sz; j++)
    {
        for (int i = 0; i < DATA_NODES; i++)
        {
            parity[j] ^= padded[i * chunk_sz + j];
        }
    }

    /* Send parity to parity node */
    memset(pkt_buf, 0, pkt_sz);
    int cmd = CMD_STORE;
    memcpy(pkt_buf, &cmd, sizeof(int));
    memcpy(pkt_buf + sizeof(int), &path_len, sizeof(int));
    memcpy(pkt_buf + 2 * sizeof(int), path, path_len);
    memcpy(pkt_buf + 2 * sizeof(int) + path_len, &loff, sizeof(long));
    memcpy(pkt_buf + 2 * sizeof(int) + path_len + sizeof(long), &chunk_sz, sizeof(long));
    memcpy(pkt_buf + 2 * sizeof(int) + path_len + 2 * sizeof(long), parity, chunk_sz);

    dfs_log("remote_store: sending parity to node %d\n", PARITY_NODE_IDX);
    tx_data_node(PARITY_NODE_IDX, pkt_buf, pkt_sz);

    char ack[sizeof(int)];
    rx_data(g_storage_handles[PARITY_NODE_IDX], ack, sizeof(int));

    /* Cleanup */
    delete[] pkt_buf;
    delete[] padded;
    delete[] parity;

    return size;
}

/*===================================================================
 * FUSE Callback Implementations
 *===================================================================*/

static int dfs_getattr(const char *path, struct stat *st)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_getattr(path=%s)\n", path);
    full_path(fpath, path);
    return dfs_log_syscall("lstat", lstat(fpath, st), 0);
}

static int dfs_readlink(const char *path, char *lnk, size_t sz)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_readlink(path=%s)\n", path);
    full_path(fpath, path);

    int ret = dfs_log_syscall("readlink", readlink(fpath, lnk, sz - 1), 0);
    if (ret >= 0)
    {
        lnk[ret] = '\0';
        ret = 0;
    }
    return ret;
}

static int dfs_mknod(const char *path, mode_t mode, dev_t dev)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_mknod(path=%s, mode=%o)\n", path, mode);
    full_path(fpath, path);

    int ret;
    if (S_ISREG(mode))
    {
        ret = dfs_log_syscall("open", open(fpath, O_CREAT | O_EXCL | O_WRONLY, mode), 0);
        if (ret >= 0)
            ret = dfs_log_syscall("close", close(ret), 0);
    }
    else if (S_ISFIFO(mode))
    {
        ret = dfs_log_syscall("mkfifo", mkfifo(fpath, mode), 0);
    }
    else
    {
        ret = dfs_log_syscall("mknod", mknod(fpath, mode, dev), 0);
    }
    return ret;
}

static int dfs_mkdir(const char *path, mode_t mode)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_mkdir(path=%s)\n", path);
    full_path(fpath, path);
    return dfs_log_syscall("mkdir", mkdir(fpath, mode), 0);
}

static int dfs_unlink(const char *path)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_unlink(path=%s)\n", path);
    full_path(fpath, path);
    return dfs_log_syscall("unlink", unlink(fpath), 0);
}

static int dfs_rmdir(const char *path)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_rmdir(path=%s)\n", path);
    full_path(fpath, path);
    return dfs_log_syscall("rmdir", rmdir(fpath), 0);
}

static int dfs_symlink(const char *target, const char *lnk)
{
    char flnk[PATH_MAX];
    dfs_log("\ndfs_symlink(target=%s, link=%s)\n", target, lnk);
    full_path(flnk, lnk);
    return dfs_log_syscall("symlink", symlink(target, flnk), 0);
}

static int dfs_rename(const char *oldp, const char *newp)
{
    char fold[PATH_MAX], fnew[PATH_MAX];
    dfs_log("\ndfs_rename(%s -> %s)\n", oldp, newp);
    full_path(fold, oldp);
    full_path(fnew, newp);
    return dfs_log_syscall("rename", rename(fold, fnew), 0);
}

static int dfs_link(const char *oldp, const char *newp)
{
    char fold[PATH_MAX], fnew[PATH_MAX];
    dfs_log("\ndfs_link(%s -> %s)\n", oldp, newp);
    full_path(fold, oldp);
    full_path(fnew, newp);
    return dfs_log_syscall("link", link(fold, fnew), 0);
}

static int dfs_chmod(const char *path, mode_t mode)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_chmod(path=%s, mode=%o)\n", path, mode);
    full_path(fpath, path);
    return dfs_log_syscall("chmod", chmod(fpath, mode), 0);
}

static int dfs_chown(const char *path, uid_t uid, gid_t gid)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_chown(path=%s, uid=%d, gid=%d)\n", path, uid, gid);
    full_path(fpath, path);
    return dfs_log_syscall("chown", chown(fpath, uid, gid), 0);
}

static int dfs_truncate(const char *path, off_t sz)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_truncate(path=%s, size=%lld)\n", path, sz);
    full_path(fpath, path);
    return dfs_log_syscall("truncate", truncate(fpath, sz), 0);
}

static int dfs_utime(const char *path, struct utimbuf *ub)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_utime(path=%s)\n", path);
    full_path(fpath, path);
    return dfs_log_syscall("utime", utime(fpath, ub), 0);
}

static int dfs_open(const char *path, struct fuse_file_info *fi)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_open(path=%s)\n", path);
    full_path(fpath, path);

    int fd = dfs_log_syscall("open", open(fpath, fi->flags), 0);
    if (fd < 0)
        return dfs_log_err("open");

    fi->fh = fd;
    return 0;
}

static int dfs_read(const char *path, char *buf, size_t sz, off_t off, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_read(path=%s, size=%zu, off=%lld)\n", path, sz, off);
    return dfs_log_syscall("remote_fetch", remote_fetch(fi->fh, path, buf, sz, off), 0);
}

static int dfs_write(const char *path, const char *buf, size_t sz, off_t off, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_write(path=%s, size=%zu, off=%lld)\n", path, sz, off);

    /* Write to local file to maintain metadata (file size) */
    int local_ret = pwrite(fi->fh, buf, sz, off);
    if (local_ret < 0)
    {
        dfs_log("  local pwrite failed: %s\n", strerror(errno));
        return -errno;
    }

    /* Write to distributed storage */
    return dfs_log_syscall("remote_store", remote_store(fi->fh, path, buf, sz, off), 0);
}

static int dfs_statfs(const char *path, struct statvfs *sv)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_statfs(path=%s)\n", path);
    full_path(fpath, path);
    return dfs_log_syscall("statvfs", statvfs(fpath, sv), 0);
}

static int dfs_flush(const char *path, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_flush(path=%s)\n", path);
    return 0;
}

static int dfs_release(const char *path, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_release(path=%s)\n", path);
    return dfs_log_syscall("close", close(fi->fh), 0);
}

static int dfs_fsync(const char *path, int dsync, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_fsync(path=%s, dsync=%d)\n", path, dsync);
#ifdef HAVE_FDATASYNC
    if (dsync)
        return dfs_log_syscall("fdatasync", fdatasync(fi->fh), 0);
#endif
    return dfs_log_syscall("fsync", fsync(fi->fh), 0);
}

#ifdef HAVE_SYS_XATTR_H
static int dfs_setxattr(const char *path, const char *name, const char *val, size_t sz, int flags)
{
    char fpath[PATH_MAX];
    full_path(fpath, path);
    return dfs_log_syscall("lsetxattr", lsetxattr(fpath, name, val, sz, flags), 0);
}

static int dfs_getxattr(const char *path, const char *name, char *val, size_t sz)
{
    char fpath[PATH_MAX];
    full_path(fpath, path);
    return dfs_log_syscall("lgetxattr", lgetxattr(fpath, name, val, sz), 0);
}

static int dfs_listxattr(const char *path, char *lst, size_t sz)
{
    char fpath[PATH_MAX];
    full_path(fpath, path);
    return dfs_log_syscall("llistxattr", llistxattr(fpath, lst, sz), 0);
}

static int dfs_removexattr(const char *path, const char *name)
{
    char fpath[PATH_MAX];
    full_path(fpath, path);
    return dfs_log_syscall("lremovexattr", lremovexattr(fpath, name), 0);
}
#endif

static int dfs_opendir(const char *path, struct fuse_file_info *fi)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_opendir(path=%s)\n", path);
    full_path(fpath, path);

    DIR *dp = opendir(fpath);
    if (!dp)
        return dfs_log_err("opendir");

    fi->fh = (intptr_t)dp;
    return 0;
}

static int dfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                       off_t off, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_readdir(path=%s)\n", path);

    DIR *dp = (DIR *)(uintptr_t)fi->fh;
    struct dirent *de = readdir(dp);
    if (!de)
        return dfs_log_err("readdir");

    do
    {
        if (filler(buf, de->d_name, NULL, 0) != 0)
        {
            dfs_log("  readdir filler buffer full\n");
            return -ENOMEM;
        }
    } while ((de = readdir(dp)) != NULL);

    return 0;
}

static int dfs_releasedir(const char *path, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_releasedir(path=%s)\n", path);
    closedir((DIR *)(uintptr_t)fi->fh);
    return 0;
}

static int dfs_fsyncdir(const char *path, int dsync, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_fsyncdir(path=%s)\n", path);
    return 0;
}

static void *dfs_init(struct fuse_conn_info *conn)
{
    dfs_log("\ndfs_init()\n");

    /* Enable big_writes capability for better performance
     * This allows FUSE to pass larger write buffers (up to max_write)
     * Without this, writes are limited to 4KB regardless of -o max_write
     */
    if (conn->capable & FUSE_CAP_BIG_WRITES)
    {
        conn->want |= FUSE_CAP_BIG_WRITES;
        dfs_log("Enabled FUSE_CAP_BIG_WRITES\n");
    }

    /* Set max_write to match our FUSE_WRITE_SIZE for optimal performance */
    conn->max_write = FUSE_WRITE_SIZE;
    dfs_log("Set max_write = %u\n", conn->max_write);

    dfs_log_conn(conn);
    dfs_log_ctx(fuse_get_context());

    /* Connect to all storage nodes */
    for (int i = 0; i < CLUSTER_SIZE; i++)
    {
        dfs_log("Connecting to node %s:%d\n", g_node_addrs[i], g_node_ports[i]);
        g_storage_handles[i] = connect_node(g_node_addrs[i], g_node_ports[i]);
        if (g_storage_handles[i] < 0)
        {
            dfs_log("Failed to connect node %d\n", i);
        }
        else
        {
            dfs_log("Connected to node %d, fd=%d\n", i, g_storage_handles[i]);
        }
    }

    return DFS_CTX;
}

static void dfs_destroy(void *userdata)
{
    dfs_log("\ndfs_destroy()\n");
    for (int i = 0; i < CLUSTER_SIZE; i++)
    {
        if (g_storage_handles[i] >= 0)
        {
            close(g_storage_handles[i]);
            dfs_log("Closed connection to node %d\n", i);
        }
    }
}

static int dfs_access(const char *path, int mask)
{
    char fpath[PATH_MAX];
    dfs_log("\ndfs_access(path=%s, mask=%o)\n", path, mask);
    full_path(fpath, path);

    int ret = access(fpath, mask);
    if (ret < 0)
        return dfs_log_err("access");
    return ret;
}

static int dfs_ftruncate(const char *path, off_t off, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_ftruncate(path=%s, off=%lld)\n", path, off);
    int ret = ftruncate(fi->fh, off);
    if (ret < 0)
        return dfs_log_err("ftruncate");
    return ret;
}

static int dfs_fgetattr(const char *path, struct stat *st, struct fuse_file_info *fi)
{
    dfs_log("\ndfs_fgetattr(path=%s)\n", path);

    if (!strcmp(path, "/"))
        return dfs_getattr(path, st);

    int ret = fstat(fi->fh, st);
    if (ret < 0)
        return dfs_log_err("fstat");
    return ret;
}

/*===================================================================
 * FUSE Operations Structure
 *===================================================================*/
struct fuse_operations dfs_ops = {
    .getattr = dfs_getattr,
    .readlink = dfs_readlink,
    .getdir = NULL,
    .mknod = dfs_mknod,
    .mkdir = dfs_mkdir,
    .unlink = dfs_unlink,
    .rmdir = dfs_rmdir,
    .symlink = dfs_symlink,
    .rename = dfs_rename,
    .link = dfs_link,
    .chmod = dfs_chmod,
    .chown = dfs_chown,
    .truncate = dfs_truncate,
    .utime = dfs_utime,
    .open = dfs_open,
    .read = dfs_read,
    .write = dfs_write,
    .statfs = dfs_statfs,
    .flush = dfs_flush,
    .release = dfs_release,
    .fsync = dfs_fsync,
#ifdef HAVE_SYS_XATTR_H
    .setxattr = dfs_setxattr,
    .getxattr = dfs_getxattr,
    .listxattr = dfs_listxattr,
    .removexattr = dfs_removexattr,
#endif
    .opendir = dfs_opendir,
    .readdir = dfs_readdir,
    .releasedir = dfs_releasedir,
    .fsyncdir = dfs_fsyncdir,
    .init = dfs_init,
    .destroy = dfs_destroy,
    .access = dfs_access,
    .ftruncate = dfs_ftruncate,
    .fgetattr = dfs_fgetattr};

static void show_usage()
{
    fprintf(stderr, "Usage: distfs-fuse [FUSE opts] rootdir mountpoint\n");
    exit(1);
}

int main(int argc, char *argv[])
{
    /* Deny running as root */
    if (getuid() == 0 || geteuid() == 0)
    {
        fprintf(stderr, "Error: cannot run as root\n");
        return 1;
    }

    fprintf(stderr, "DistFS FUSE version %d.%d\n", FUSE_MAJOR_VERSION, FUSE_MINOR_VERSION);

    if (argc < 3 || argv[argc - 2][0] == '-' || argv[argc - 1][0] == '-')
    {
        show_usage();
    }

    /* Allocate DistFS context */
    struct dfs_context *ctx = (struct dfs_context *)malloc(sizeof(struct dfs_context));
    if (!ctx)
    {
        perror("malloc");
        return 1;
    }

    /* Set root directory from args */
    ctx->root_path = realpath(argv[argc - 2], NULL);
    argv[argc - 2] = argv[argc - 1];
    argv[argc - 1] = NULL;
    argc--;

    /* Initialize logging */
    ctx->log_fp = dfs_log_init();

    /* Use default node addresses and ports */
    for (int i = 0; i < CLUSTER_SIZE; i++)
    {
        g_node_addrs[i] = DEFAULT_NODE_ADDRS[i];
        g_node_ports[i] = DEFAULT_NODE_PORTS[i];
    }

    /* Add FUSE options for optimization:
     * -s: single-threaded mode to avoid connection issues
     * -o big_writes: allow larger write buffers (up to max_write)
     * -o max_write=131072: set maximum write size to 128KB (FUSE_WRITE_SIZE)
     *
     * big_writes is critical for performance - without it, FUSE limits writes to 4KB
     */
    char **new_argv = (char **)malloc((argc + 4) * sizeof(char *));
    for (int i = 0; i < argc; i++)
    {
        new_argv[i] = argv[i];
    }
    new_argv[argc] = (char *)"-s";
    new_argv[argc + 1] = (char *)"-o";
    new_argv[argc + 2] = (char *)"big_writes,max_write=131072";
    new_argv[argc + 3] = NULL;
    argc += 3;

    fprintf(stderr, "Starting FUSE main loop (single-threaded, big_writes enabled, max_write=128KB)...\n");
    int ret = fuse_main(argc, new_argv, &dfs_ops, ctx);
    fprintf(stderr, "FUSE main returned %d\n", ret);

    free(new_argv);
    return ret;
}
