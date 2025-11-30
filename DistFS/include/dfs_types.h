/*
 * DistFS - Distributed File System
 * Type definitions and data structures
 */

#ifndef DFS_TYPES_H
#define DFS_TYPES_H

#include <stdint.h>
#include <stdio.h>
#include <limits.h>

/* FUSE API version - must be defined before including fuse.h */
#define FUSE_USE_VERSION 26

/* Enable pwrite/pread */
#undef _XOPEN_SOURCE
#define _XOPEN_SOURCE 500

/* DistFS state structure - passed via FUSE context */
struct dfs_context {
    FILE *log_fp;
    char *root_path;
};

/* Accessor macro for DistFS context in FUSE callbacks */
#define DFS_CTX ((struct dfs_context *) fuse_get_context()->private_data)

/* Packet header for network protocol */
struct pkt_hdr {
    uint8_t  cmd;
    uint32_t data_len;
    uint64_t offset;
    uint16_t path_len;
} __attribute__((packed));

/* Storage request/response structure */
struct storage_req {
    int cmd_type;
    char filepath[256];
    long offset;
    long chunk_len;
    char *data_buf;
};

struct storage_resp {
    int status;
    int data_len;
    char *data_buf;
};

#endif /* DFS_TYPES_H */

