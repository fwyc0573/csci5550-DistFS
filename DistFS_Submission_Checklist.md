# DistFS - 提交规范与清单

## 1. 作业要求摘要

根据 `57361341.md` 中的作业要求：

> **Section 3 - Deliverables**:
> Please submit your source code to Blackboard. Make sure it can be compiled by GCC/G++ compilers on Linux.

### 关键要求：
- 提交**源代码**到 Blackboard
- 代码必须能够使用 **GCC/G++ 在 Linux** 上编译
- **截止日期**: December 11, 2025, 23:59:59
- **不接受迟交**

## 2. 必须提交的文件

### 2.1 源代码目录

```
DistFS/
├── CMakeLists.txt                          # 主构建配置 ✅
├── cmake/
│   └── FindFuse2.cmake                     # FUSE 查找模块 ✅
├── include/
│   ├── dfs_common.h                        # 共享常量 ✅
│   ├── dfs_log.h                           # 日志接口 ✅
│   └── dfs_types.h                         # 类型定义 ✅
├── src/
│   ├── common/
│   │   ├── CMakeLists.txt                  # ✅
│   │   └── dfs_logger.c                    # 日志实现 ✅
│   ├── fuse_client/
│   │   ├── CMakeLists.txt                  # ✅
│   │   └── dfs_fuse_main.cpp               # FUSE 客户端 ✅
│   └── storage_node/
│       ├── CMakeLists.txt                  # ✅
│       └── dfs_storage.cpp                 # Storage 服务器 ✅
└── scripts/
    └── run_cluster.sh                      # 启动脚本 (可选) ✅
```

### 2.2 文档（可选但推荐）

```
DistFS/
├── README.md                               # 项目说明 (可选)
└── docs/
    └── design.md                           # 设计文档 (可选)
```

## 3. 不应提交的内容

### 3.1 必须删除的目录和文件

| 路径 | 说明 |
|------|------|
| `build/` | CMake 构建目录 |
| `release/` | 编译产物（二进制文件） |
| `test/` | 测试数据和运行时目录 |
| `mountdir/` | FUSE 挂载点 |
| `rootdir/` | 本地元数据存储 |
| `*.log` | 日志文件 |
| `*.o`, `*.a` | 编译中间文件 |

### 3.2 Git 忽略文件（如果使用 Git）

建议创建 `.gitignore`：
```gitignore
# Build artifacts
build/
release/
*.o
*.a

# Runtime directories
test/
mountdir/
rootdir/

# Logs
*.log
*.out

# IDE files
.vscode/
.idea/
*.swp
```

## 4. 提交前清理步骤

### 4.1 清理命令

```bash
cd DistFS

# 删除构建产物
rm -rf build/
rm -rf release/

# 删除测试数据
rm -rf test/
rm -rf mountdir/
rm -rf rootdir/

# 删除日志
rm -f *.log
rm -f *.out

# 验证目录结构
find . -type f -name "*.cpp" -o -name "*.c" -o -name "*.h" -o -name "CMakeLists.txt" -o -name "*.cmake" -o -name "*.sh"
```

### 4.2 清理后的目录结构验证

```bash
$ tree DistFS/
DistFS/
├── CMakeLists.txt
├── cmake/
│   └── FindFuse2.cmake
├── include/
│   ├── dfs_common.h
│   ├── dfs_log.h
│   └── dfs_types.h
├── scripts/
│   └── run_cluster.sh
└── src/
    ├── common/
    │   ├── CMakeLists.txt
    │   └── dfs_logger.c
    ├── fuse_client/
    │   ├── CMakeLists.txt
    │   └── dfs_fuse_main.cpp
    └── storage_node/
        ├── CMakeLists.txt
        └── dfs_storage.cpp

7 directories, 12 files
```

## 5. 打包与提交

### 5.1 打包命令

```bash
# 创建带学号的压缩包
tar -czvf 57361341_DistFS.tar.gz DistFS/

# 或使用 zip
zip -r 57361341_DistFS.zip DistFS/
```

### 5.2 验证打包内容

```bash
tar -tzvf 57361341_DistFS.tar.gz
# 或
unzip -l 57361341_DistFS.zip
```

### 5.3 提交到 Blackboard

1. 登录 Blackboard
2. 进入 CSCI5550 课程
3. 找到 Programming Project 提交入口
4. 上传 `57361341_DistFS.tar.gz` 或 `57361341_DistFS.zip`
5. 确认提交成功

## 6. 编译验证

提交前务必在干净环境中验证编译：

```bash
# 解压
tar -xzvf 57361341_DistFS.tar.gz
cd DistFS

# 编译
mkdir build && cd build
cmake ..
make -j4

# 验证二进制文件生成
ls -la ../release/
# 应该看到:
#   distfs-fuse
#   distfs-storage
```

## 7. Demo 准备

根据作业要求，需要准备以下测试用例的演示：

| 测试 | 分值 | 准备内容 |
|-----|------|---------|
| Test 1 | 10% | 10个 4 MiB 文件，展示分片存储 |
| Test 2 | 10% | 1个 40 MiB 文件，展示分片存储 |
| Test 3 | 20% | 1个 400 MiB 文件，展示分片存储 |
| Test 4 | 10% | 读取 4 MiB 文件 |
| Test 5 | 10% | 读取 40 MiB 文件 |
| Test 6 | 10% | 读取 400 MiB 文件 |
| Test 7 | 10% | 停止1个节点后读取 4 MiB |
| Test 8 | 20% | 停止1个节点后读取 400 MiB |

**Bonus** (5%): 大文件读写性能最快

### 7.1 Demo 脚本建议

```bash
#!/bin/bash
# demo.sh - Demo preparation script

# 1. Start cluster
cd test/node0 && ../../release/distfs-storage 9000 &
cd test/node1 && ../../release/distfs-storage 9001 &
cd test/node2 && ../../release/distfs-storage 9002 &
cd test && ../release/distfs-fuse -s rootdir/ mountdir/ &

# 2. Create test files
dd if=/dev/urandom of=/tmp/test_4mb.bin bs=1M count=4
dd if=/dev/urandom of=/tmp/test_40mb.bin bs=1M count=40
dd if=/dev/urandom of=/tmp/test_400mb.bin bs=1M count=400

# 3. Write files to MYFS
for i in {1..10}; do cp /tmp/test_4mb.bin mountdir/file_4mb_$i.bin; done
cp /tmp/test_40mb.bin mountdir/
cp /tmp/test_400mb.bin mountdir/

# 4. List files
ls -la mountdir/

# 5. Show fragments
ls -la test/node0/data/
ls -la test/node1/data/
ls -la test/node2/data/
```

## 8. 最终检查清单

提交前确认以下事项：

- [ ] 源代码完整（所有 `.cpp`, `.c`, `.h` 文件）
- [ ] CMakeLists.txt 和 cmake 模块完整
- [ ] 已删除 `build/`, `release/`, `test/` 目录
- [ ] 已删除所有日志文件
- [ ] 在干净环境中编译通过
- [ ] 压缩包命名正确（包含学号）
- [ ] 8个测试用例全部通过验证

