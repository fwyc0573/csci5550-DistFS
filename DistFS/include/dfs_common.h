/*
 * DistFS - Distributed File System
 * Common definitions and constants
 */

#ifndef DFS_COMMON_H
#define DFS_COMMON_H

#include <stdint.h>
#include <stddef.h>

/* Cluster configuration: n=3 nodes (2 data + 1 parity) */
#define CLUSTER_SIZE 3
#define DATA_NODES 2
#define PARITY_NODE_IDX 2 /* Last node stores parity (index 2) */

/* Network buffer and chunk sizes */
#define NET_BUF_CAP (1 * 1024 * 1024) /* 1 MiB max chunk */
#define MAX_FILEPATH 256

/* Chunk size configuration for performance optimization
 * FUSE_WRITE_SIZE: The size of data FUSE passes per write call (with big_writes enabled)
 * NODE_CHUNK_SIZE: The size stored per node per write = FUSE_WRITE_SIZE / DATA_NODES
 *
 * Larger chunk sizes reduce network request count and improve throughput.
 * Default FUSE is 4096 bytes -> 2048 per node
 * With big_writes, we use 131072 (128KB) -> 65536 (64KB) per node
 */
#define FUSE_WRITE_SIZE 131072 /* 128 KB - requires big_writes FUSE option */
#define NODE_CHUNK_SIZE 65536  /* 64 KB per node per write (FUSE_WRITE_SIZE / DATA_NODES) */

/* Command types for client-server protocol */
#define CMD_FETCH 0x01
#define CMD_STORE 0x02
#define CMD_DELETE 0x03

/* Response codes */
#define RESP_OK 0x10
#define RESP_FAIL 0x11

/* Default server configuration
 * Cluster deployment: VM-b (10.0.52.5) runs node0 & node1, VM-c (10.0.52.6) runs node2 (parity)
 */
static const char *DEFAULT_NODE_ADDRS[CLUSTER_SIZE] = {
    "10.0.52.5", /* Node 0 (data) on VM-b */
    "10.0.52.5", /* Node 1 (data) on VM-b */
    "10.0.52.6"  /* Node 2 (parity) on VM-c */
};

static const int DEFAULT_NODE_PORTS[CLUSTER_SIZE] = {
    9000,
    9001,
    9002};

/* Utility macros */
#define CALC_CHUNK_SIZE(total, width) (((total) + (width) - 1) / (width))

#endif /* DFS_COMMON_H */
