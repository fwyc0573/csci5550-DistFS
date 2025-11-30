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

/* Command types for client-server protocol */
#define CMD_FETCH 0x01
#define CMD_STORE 0x02
#define CMD_DELETE 0x03

/* Response codes */
#define RESP_OK 0x10
#define RESP_FAIL 0x11

/* Default server configuration
 * For local testing: all nodes on 127.0.0.1
 * For cluster deployment: update to actual node IPs (e.g., 10.0.50.5, 10.0.50.6)
 */
static const char *DEFAULT_NODE_ADDRS[CLUSTER_SIZE] = {
    "127.0.0.1",
    "127.0.0.1",
    "127.0.0.1"};

static const int DEFAULT_NODE_PORTS[CLUSTER_SIZE] = {
    9000,
    9001,
    9002};

/* Utility macros */
#define CALC_CHUNK_SIZE(total, width) (((total) + (width) - 1) / (width))

#endif /* DFS_COMMON_H */
