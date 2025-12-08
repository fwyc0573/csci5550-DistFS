# DistFS - 分布式文件系统开发文档

## 1. 项目概述

DistFS 是一个基于 FUSE 2.9.x 的分布式文件系统实现，用于 CSCI5550 课程期末项目。该系统通过将文件数据分片存储到多个 storage nodes，并使用 XOR-based erasure coding 实现容错能力。

### 1.1 核心功能

- **分布式写入**：将文件数据分片存储到多个 storage nodes
- **分布式读取**：从 storage nodes 聚合数据重建原始文件
- **容错恢复**：任意单节点故障时，可通过 XOR parity 恢复数据
- **文件列表**：显示 FUSE 挂载点中的文件

### 1.2 项目结构

```
DistFS/
├── CMakeLists.txt              # 主构建配置
├── cmake/
│   └── FindFuse2.cmake         # FUSE 2.x 查找模块
├── include/
│   ├── dfs_common.h            # 共享常量和协议定义
│   ├── dfs_log.h               # 日志接口
│   └── dfs_types.h             # 类型定义
├── src/
│   ├── common/
│   │   ├── CMakeLists.txt
│   │   └── dfs_logger.c        # 日志实现
│   ├── fuse_client/
│   │   ├── CMakeLists.txt
│   │   └── dfs_fuse_main.cpp   # FUSE 客户端
│   └── storage_node/
│       ├── CMakeLists.txt
│       └── dfs_storage.cpp     # Storage node 服务器
└── scripts/
    └── run_cluster.sh          # 集群启动脚本
```

## 2. 系统架构设计

### 2.1 集群配置 (n=3)

根据作业要求设置 `n=3`：
- **Node 0** (port 9000): Data node 0 - 存储数据分片 0
- **Node 1** (port 9001): Data node 1 - 存储数据分片 1  
- **Node 2** (port 9002): Parity node - 存储 XOR parity

### 2.2 Erasure Coding 策略

采用简单的 XOR-based parity：

```
Parity = Data_0 XOR Data_1
```

**恢复能力**：
- Node 0 故障: `Data_0 = Data_1 XOR Parity`
- Node 1 故障: `Data_1 = Data_0 XOR Parity`
- Node 2 (Parity) 故障: 无需恢复，直接从 Data_0 和 Data_1 读取

### 2.3 数据分片方法

对于大小为 `S` 的写入数据：
1. 计算每节点 chunk 大小: `chunk_sz = (S + DATA_NODES - 1) / DATA_NODES`
2. 将数据均分为 `DATA_NODES` (2) 个 chunks
3. 对所有 data chunks 执行 XOR 计算得到 parity chunk
4. 分别发送到对应 storage nodes

**示例**：4096 字节写入
- chunk_sz = (4096 + 2 - 1) / 2 = 2048 字节
- Data Node 0 存储: bytes[0:2048]
- Data Node 1 存储: bytes[2048:4096]
- Parity Node 存储: bytes[0:2048] XOR bytes[2048:4096]

## 3. 模块设计与实现

### 3.1 Storage Node Server (`dfs_storage.cpp`)

#### 网络协议

采用简单的二进制协议：

**STORE 请求格式**:
```
[CMD_STORE:4] [path_len:4] [path:path_len] [offset:8] [chunk_sz:8] [data:chunk_sz]
```

**FETCH 请求格式**:
```
[CMD_FETCH:4] [offset:8] [req_size:8] [path_len:4] [path:path_len]
```

**响应格式**:
```
[status:4] [data_len:4] [data:data_len]  // FETCH response
[status:4]                                // STORE response
```

#### 数据存储格式

每个 chunk 存储为独立文件：
```
./data/{filename}_{offset}
```
例如: `./data/test.bin_0`, `./data/test.bin_4096`

#### 关键实现 - handle_fetch

**优化后的实现**（解决 400 MiB 文件性能问题）：
- 直接计算 chunk 文件名，避免目录扫描
- 使用 `stat()` 检查文件存在
- 使用低级 I/O (`open/read/close`) 替代 `fstream`
- 分块发送数据 (64KB blocks)

### 3.2 FUSE Client (`dfs_fuse_main.cpp`)

#### 核心 FUSE 回调

| 回调函数 | 功能 |
|---------|------|
| `dfs_init` | 初始化，连接所有 storage nodes |
| `dfs_read` | 调用 `remote_fetch` 从分布式存储读取 |
| `dfs_write` | 调用 `remote_store` 写入分布式存储 |
| `dfs_readdir` | 列出目录内容 |
| `dfs_getattr` | 获取文件属性 |

#### 数据分片写入 (`remote_store`)

```cpp
// 1. 计算 chunk 大小
long chunk_sz = (size + DATA_NODES - 1) / DATA_NODES;

// 2. 发送数据到 data nodes
for (int i = 0; i < DATA_NODES; i++) {
    // 发送 buf[i*chunk_sz : (i+1)*chunk_sz] 到 node i
}

// 3. 计算 parity
for (size_t j = 0; j < chunk_sz; j++) {
    for (int i = 0; i < DATA_NODES; i++) {
        parity[j] ^= data[i * chunk_sz + j];
    }
}

// 4. 发送 parity 到 parity node
```

#### 数据重组读取 (`remote_fetch`)

```cpp
// 1. 向所有节点发送 FETCH 请求
// 2. 接收各节点数据
// 3. 如果某 data node 失败，使用 XOR 恢复
if (failed_node >= 0 && failed_node < DATA_NODES) {
    for (int i = 0; i < max_chunk; i++) {
        char recovered = 0;
        for (int j = 0; j < CLUSTER_SIZE; j++) {
            if (j != failed_node)
                recovered ^= node_data[j][i];
        }
        node_data[failed_node][i] = recovered;
    }
}
// 4. 交错合并数据 (interleave in 2048-byte chunks)
```

### 3.3 Common Components

#### `dfs_common.h` - 协议定义

```cpp
#define CLUSTER_SIZE 3
#define DATA_NODES 2
#define PARITY_NODE_IDX 2
#define NET_BUF_CAP (1 * 1024 * 1024)  // 1 MiB
#define CMD_FETCH 0x01
#define CMD_STORE 0x02
#define RESP_OK 0x10
#define RESP_FAIL 0x11
```

#### `dfs_logger.c` - 日志系统

提供统一的日志接口，支持 FUSE 结构体的格式化输出。

## 4. 关键技术决策

### 4.1 Per-Node Chunk Size (2048 bytes)

选择 2048 字节作为每节点 chunk 大小的原因：
- FUSE 默认写入粒度为 4096 字节
- 4096 / DATA_NODES(2) = 2048 字节
- 保持数据对齐，简化交错逻辑

### 4.2 数据交错策略

读取时需要正确交错重组数据：
```
Write order:  [Chunk0_Node0][Chunk0_Node1][Chunk1_Node0][Chunk1_Node1]...
Storage:      Node0: [Chunk0_Node0][Chunk1_Node0]...
              Node1: [Chunk0_Node1][Chunk1_Node1]...
Read combine: Interleave in 2048-byte blocks
```

### 4.3 容错恢复实现

- **检测**：通过 socket 读取失败识别节点故障
- **恢复**：使用剩余节点数据进行 XOR 计算
- **限制**：仅支持单节点故障恢复

### 4.4 与 base_demo 的差异化设计

| 方面 | base_demo | DistFS |
|------|-----------|--------|
| 集群大小 | n=4 | n=3 |
| 命名约定 | bb_*, BBFS | dfs_*, DistFS |
| 协议命令 | 不同值 | CMD_FETCH=0x01, CMD_STORE=0x02 |
| 端口范围 | 8000+ | 9000-9002 |
| 日志系统 | 简单 | 结构化 |
| Buffer 管理 | 固定 | 动态分配 |

## 5. 已知问题和解决方案

### 5.1 400 MiB 文件读取性能问题

**问题**：读取 400 MiB 文件时 FUSE 崩溃
**原因**：storage node 的 `handle_fetch` 扫描整个数据目录（~100,000 个文件）
**解决**：直接计算 chunk 文件名，避免目录扫描

### 5.2 并发读取数据损坏

**问题**：多线程 FUSE 导致数据竞争
**解决**：使用 mutex 保护远程操作，并添加 `-s` 参数启用单线程模式

### 5.3 连接中断恢复

**问题**：长时间操作后连接断开
**解决**：添加 `reconnect_node()` 和 `tx_data_node()` 实现自动重连

## 6. 测试结果

| 测试用例 | 描述 | 结果 |
|---------|------|------|
| Test 1 | 写入 4 MiB 文件 | ✅ 通过 |
| Test 2 | 读取 4 MiB 文件 | ✅ 通过 |
| Test 3 | 写入 40 MiB 文件 | ✅ 通过 |
| Test 4 | 读取 40 MiB 文件 | ✅ 通过 |
| Test 5 | 写入 400 MiB 文件 | ✅ 通过 |
| Test 6 | 读取 400 MiB 文件 | ✅ 通过 |
| Test 7 | 容错读取 (Node 0 down) | ✅ 通过 |
| Test 8 | 容错读取 (Node 1 down) | ✅ 通过 |

## 7. 编译与运行

### 7.1 编译

```bash
cd DistFS
mkdir build && cd build
cmake ..
make -j4
```

### 7.2 运行 Storage Nodes

```bash
cd test/node0 && ../../release/distfs-storage 9000 &
cd test/node1 && ../../release/distfs-storage 9001 &
cd test/node2 && ../../release/distfs-storage 9002 &
```

### 7.3 运行 FUSE Client

```bash
cd test
../release/distfs-fuse -s rootdir/ mountdir/
```

### 7.4 测试

```bash
# 写入文件
cp /path/to/file mountdir/

# 读取文件
cp mountdir/file /tmp/output

# 验证
md5sum /path/to/file /tmp/output
```

