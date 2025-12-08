#!/bin/bash

# DistFS Test Script - 按照评分标准执行所有测试用例
# 使用方法: ./run_tests.sh [test_number]
# 不带参数则运行所有测试

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
TEST_DIR="$PROJECT_DIR/test"
MOUNT_DIR="$TEST_DIR/mountdir"
LOCAL_DIR="$TEST_DIR/local_files"
OUTPUT_DIR="$TEST_DIR/output"

# VM 配置
VM_B="10.0.52.5"
VM_C="10.0.52.6"
SSH_USER="csci5550"

# 颜色输出
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

log_info() { echo -e "${GREEN}[INFO]${NC} $1"; }
log_warn() { echo -e "${YELLOW}[WARN]${NC} $1"; }
log_error() { echo -e "${RED}[ERROR]${NC} $1"; }
log_test() { echo -e "\n${YELLOW}========================================${NC}"; echo -e "${YELLOW} $1${NC}"; echo -e "${YELLOW}========================================${NC}"; }

# 初始化测试环境
init_test_env() {
    log_info "初始化测试环境..."
    mkdir -p "$LOCAL_DIR" "$OUTPUT_DIR"
    
    # 检查 FUSE 挂载
    if ! mount | grep -q "$MOUNT_DIR"; then
        log_error "FUSE 未挂载! 请先启动 FUSE 客户端"
        exit 1
    fi
    log_info "FUSE 挂载正常: $MOUNT_DIR"
}

# 生成测试文件
generate_test_file() {
    local size_mb=$1
    local filename=$2
    local filepath="$LOCAL_DIR/$filename"
    
    if [ ! -f "$filepath" ]; then
        log_info "生成测试文件: $filename ($size_mb MiB)"
        dd if=/dev/urandom of="$filepath" bs=1M count=$size_mb status=progress 2>&1
    else
        log_info "测试文件已存在: $filename"
    fi
}

# 显示节点上的分片情况
show_fragments() {
    local filename=$1
    echo ""
    log_info "显示文件 '$filename' 在各节点的分片情况:"
    
    echo "--- Node 0 (VM-b:9000) ---"
    ssh ${SSH_USER}@${VM_B} "ls -lh ~/distfs/node0/data/ | grep '$filename' | head -10" 2>/dev/null || echo "  (无分片)"
    
    echo "--- Node 1 (VM-b:9001) ---"
    ssh ${SSH_USER}@${VM_B} "ls -lh ~/distfs/node1/data/ | grep '$filename' | head -10" 2>/dev/null || echo "  (无分片)"
    
    echo "--- Node 2 (VM-c:9002 - Parity) ---"
    ssh ${SSH_USER}@${VM_C} "ls -lh ~/distfs/node2/data/ | grep '$filename' | head -10" 2>/dev/null || echo "  (无分片)"
    
    echo ""
    log_info "各节点分片数量统计:"
    echo "  Node 0: $(ssh ${SSH_USER}@${VM_B} "ls ~/distfs/node0/data/ 2>/dev/null | grep '$filename' | wc -l") 个分片"
    echo "  Node 1: $(ssh ${SSH_USER}@${VM_B} "ls ~/distfs/node1/data/ 2>/dev/null | grep '$filename' | wc -l") 个分片"
    echo "  Node 2: $(ssh ${SSH_USER}@${VM_C} "ls ~/distfs/node2/data/ 2>/dev/null | grep '$filename' | wc -l") 个分片"
}

# 验证文件完整性
verify_file() {
    local original=$1
    local copied=$2
    
    log_info "验证文件完整性..."
    local md5_orig=$(md5sum "$original" | awk '{print $1}')
    local md5_copy=$(md5sum "$copied" | awk '{print $1}')
    
    echo "  原始文件 MD5: $md5_orig"
    echo "  复制文件 MD5: $md5_copy"
    
    if [ "$md5_orig" == "$md5_copy" ]; then
        log_info "✓ 文件验证通过!"
        return 0
    else
        log_error "✗ 文件验证失败!"
        return 1
    fi
}

# ============================================
# 测试用例实现
# ============================================

# Test 1: 写入 10 个 4 MiB 文件 (10%)
test_case_1() {
    log_test "Test Case 1 (10%): 写入 10 个 4 MiB 文件"
    
    for i in $(seq 1 10); do
        local filename="test_4mb_${i}.bin"
        generate_test_file 4 "$filename"
        
        log_info "[$i/10] 写入 $filename 到 MYFS..."
        time cp "$LOCAL_DIR/$filename" "$MOUNT_DIR/$filename"
    done
    
    echo ""
    log_info "列出 MYFS 中的文件:"
    ls -lh "$MOUNT_DIR/"
    
    show_fragments "test_4mb"
}

# Test 2: 写入 1 个 40 MiB 文件 (10%)
test_case_2() {
    log_test "Test Case 2 (10%): 写入 1 个 40 MiB 文件"
    
    local filename="test_40mb.bin"
    generate_test_file 40 "$filename"
    
    log_info "写入 $filename 到 MYFS..."
    time cp "$LOCAL_DIR/$filename" "$MOUNT_DIR/$filename"
    
    echo ""
    log_info "列出 MYFS 中的文件:"
    ls -lh "$MOUNT_DIR/"
    
    show_fragments "test_40mb"
}

# Test 3: 写入 1 个 400 MiB 文件 (20%)
test_case_3() {
    log_test "Test Case 3 (20%): 写入 1 个 400 MiB 文件"
    
    local filename="test_400mb.bin"
    generate_test_file 400 "$filename"
    
    log_info "写入 $filename 到 MYFS..."
    time cp "$LOCAL_DIR/$filename" "$MOUNT_DIR/$filename"
    
    echo ""
    log_info "列出 MYFS 中的文件:"
    ls -lh "$MOUNT_DIR/"
    
    show_fragments "test_400mb"
}

# Test 4: 读取 4 MiB 文件 (10%)
test_case_4() {
    log_test "Test Case 4 (10%): 读取 4 MiB 文件"
    
    local filename="test_4mb_1.bin"
    local output="$OUTPUT_DIR/$filename"
    
    log_info "从 MYFS 读取 $filename..."
    rm -f "$output"
    time cp "$MOUNT_DIR/$filename" "$output"
    
    verify_file "$LOCAL_DIR/$filename" "$output"
}

# Test 5: 读取 40 MiB 文件 (10%)
test_case_5() {
    log_test "Test Case 5 (10%): 读取 40 MiB 文件"
    
    local filename="test_40mb.bin"
    local output="$OUTPUT_DIR/$filename"
    
    log_info "从 MYFS 读取 $filename..."
    rm -f "$output"
    time cp "$MOUNT_DIR/$filename" "$output"
    
    verify_file "$LOCAL_DIR/$filename" "$output"
}

# Test 6: 读取 400 MiB 文件 (10%)
test_case_6() {
    log_test "Test Case 6 (10%): 读取 400 MiB 文件"
    
    local filename="test_400mb.bin"
    local output="$OUTPUT_DIR/$filename"
    
    log_info "从 MYFS 读取 $filename..."
    rm -f "$output"
    time cp "$MOUNT_DIR/$filename" "$output"
    
    verify_file "$LOCAL_DIR/$filename" "$output"
}

# Test 7: 关闭一个节点后读取 4 MiB 文件 (10%)
test_case_7() {
    log_test "Test Case 7 (10%): 容错测试 - 关闭一个节点后读取 4 MiB 文件"
    
    log_warn "请手动关闭一个 storage 节点 (由 TA 选择)"
    echo ""
    echo "关闭节点的命令示例:"
    echo "  关闭 Node 0: ssh ${SSH_USER}@${VM_B} 'pkill -f \"distfs-storage 9000\"'"
    echo "  关闭 Node 1: ssh ${SSH_USER}@${VM_B} 'pkill -f \"distfs-storage 9001\"'"
    echo "  关闭 Node 2: ssh ${SSH_USER}@${VM_C} 'pkill -f \"distfs-storage 9002\"'"
    echo ""
    read -p "节点已关闭后按 Enter 继续..."
    
    local filename="test_4mb_1.bin"
    local output="$OUTPUT_DIR/fault_${filename}"
    
    log_info "从 MYFS 读取 $filename (容错模式)..."
    rm -f "$output"
    time cp "$MOUNT_DIR/$filename" "$output"
    
    verify_file "$LOCAL_DIR/$filename" "$output"
}

# Test 8: 关闭一个节点后读取 400 MiB 文件 (20%)
test_case_8() {
    log_test "Test Case 8 (20%): 容错测试 - 关闭一个节点后读取 400 MiB 文件"
    
    log_warn "确保上一步关闭的节点仍然处于关闭状态"
    read -p "确认后按 Enter 继续..."
    
    local filename="test_400mb.bin"
    local output="$OUTPUT_DIR/fault_${filename}"
    
    log_info "从 MYFS 读取 $filename (容错模式)..."
    rm -f "$output"
    time cp "$MOUNT_DIR/$filename" "$output"
    
    verify_file "$LOCAL_DIR/$filename" "$output"
}

# 显示帮助信息
show_help() {
    echo "DistFS 测试脚本"
    echo ""
    echo "使用方法: $0 [选项]"
    echo ""
    echo "选项:"
    echo "  1-8     运行指定的测试用例"
    echo "  all     运行所有测试用例 (1-6)"
    echo "  fault   运行容错测试 (7-8)"
    echo "  clean   清理测试数据"
    echo "  status  检查集群状态"
    echo "  help    显示此帮助信息"
    echo ""
    echo "测试用例:"
    echo "  1 - (10%) 写入 10 个 4 MiB 文件"
    echo "  2 - (10%) 写入 1 个 40 MiB 文件"
    echo "  3 - (20%) 写入 1 个 400 MiB 文件"
    echo "  4 - (10%) 读取 4 MiB 文件"
    echo "  5 - (10%) 读取 40 MiB 文件"
    echo "  6 - (10%) 读取 400 MiB 文件"
    echo "  7 - (10%) 容错: 关闭1节点后读取 4 MiB"
    echo "  8 - (20%) 容错: 关闭1节点后读取 400 MiB"
}

# 检查集群状态
check_status() {
    log_test "检查 DistFS 集群状态"
    
    echo "=== Storage Nodes ==="
    echo "Node 0 (VM-b:9000):"
    ssh ${SSH_USER}@${VM_B} "ps aux | grep 'distfs-storage 9000' | grep -v grep" 2>/dev/null && echo "  ✓ 运行中" || echo "  ✗ 未运行"
    
    echo "Node 1 (VM-b:9001):"
    ssh ${SSH_USER}@${VM_B} "ps aux | grep 'distfs-storage 9001' | grep -v grep" 2>/dev/null && echo "  ✓ 运行中" || echo "  ✗ 未运行"
    
    echo "Node 2 (VM-c:9002):"
    ssh ${SSH_USER}@${VM_C} "ps aux | grep 'distfs-storage 9002' | grep -v grep" 2>/dev/null && echo "  ✓ 运行中" || echo "  ✗ 未运行"
    
    echo ""
    echo "=== FUSE Client ==="
    if mount | grep -q "$MOUNT_DIR"; then
        echo "  ✓ FUSE 已挂载: $MOUNT_DIR"
    else
        echo "  ✗ FUSE 未挂载"
    fi
    
    echo ""
    echo "=== 存储统计 ==="
    echo "Node 0 分片数: $(ssh ${SSH_USER}@${VM_B} 'ls ~/distfs/node0/data/ 2>/dev/null | wc -l')"
    echo "Node 1 分片数: $(ssh ${SSH_USER}@${VM_B} 'ls ~/distfs/node1/data/ 2>/dev/null | wc -l')"
    echo "Node 2 分片数: $(ssh ${SSH_USER}@${VM_C} 'ls ~/distfs/node2/data/ 2>/dev/null | wc -l')"
}

# 清理测试数据
clean_test_data() {
    log_test "清理测试数据"
    
    # 临时禁用 set -e，确保清理脚本不会因为单个命令失败而退出
    set +e
    
    log_info "停止远程 Storage Node 进程..."
    ssh ${SSH_USER}@${VM_B} "pkill -9 -f 'distfs-storage'" 2>/dev/null
    ssh ${SSH_USER}@${VM_C} "pkill -9 -f 'distfs-storage'" 2>/dev/null
    sleep 1
    
    log_info "卸载 FUSE 挂载点..."
    if mount | grep -q "$MOUNT_DIR"; then
        fusermount -uz "$MOUNT_DIR" 2>/dev/null
        if [ $? -eq 0 ]; then
            log_info "FUSE 卸载成功"
        else
            log_warn "FUSE 卸载失败，尝试强制卸载..."
            sudo umount -l "$MOUNT_DIR" 2>/dev/null
        fi
    else
        log_info "FUSE 未挂载，跳过卸载"
    fi
    
    log_info "清理本地测试文件..."
    rm -rf "$LOCAL_DIR"/* "$OUTPUT_DIR"/* 2>/dev/null
    
    log_info "清理 MYFS 挂载点文件..."
    rm -rf "$MOUNT_DIR"/* 2>/dev/null
    
    log_info "清理 rootdir 元数据..."
    rm -rf "$TEST_DIR/rootdir"/* 2>/dev/null
    
    log_info "清理远程节点数据..."
    
    # Node 0 和 Node 1 在 VM-b - 删除整个目录并重建
    log_info "清理 Node 0 (VM-b)..."
    ssh ${SSH_USER}@${VM_B} "rm -rf ~/distfs/node0/data && mkdir -p ~/distfs/node0/data" 2>/dev/null
    
    log_info "清理 Node 1 (VM-b)..."
    ssh ${SSH_USER}@${VM_B} "rm -rf ~/distfs/node1/data && mkdir -p ~/distfs/node1/data" 2>/dev/null
    
    # Node 2 在 VM-c - 删除整个目录并重建
    log_info "清理 Node 2 (VM-c)..."
    ssh ${SSH_USER}@${VM_C} "rm -rf ~/distfs/node2/data && mkdir -p ~/distfs/node2/data" 2>/dev/null
    
    # 验证清理结果
    log_info "验证清理结果..."
    local node0_count=$(ssh ${SSH_USER}@${VM_B} "ls ~/distfs/node0/data/ 2>/dev/null | wc -l")
    local node1_count=$(ssh ${SSH_USER}@${VM_B} "ls ~/distfs/node1/data/ 2>/dev/null | wc -l")
    local node2_count=$(ssh ${SSH_USER}@${VM_C} "ls ~/distfs/node2/data/ 2>/dev/null | wc -l")
    
    echo "  Node 0 剩余分片: ${node0_count:-0}"
    echo "  Node 1 剩余分片: ${node1_count:-0}"
    echo "  Node 2 剩余分片: ${node2_count:-0}"
    
    # 恢复 set -e
    set -e
    
    log_info "清理完成!"
    log_warn "注意: FUSE 已卸载，如需继续测试请重新挂载 FUSE 客户端"
}

# 主函数
main() {
    cd "$PROJECT_DIR"
    
    case "${1:-help}" in
        1) init_test_env; test_case_1 ;;
        2) init_test_env; test_case_2 ;;
        3) init_test_env; test_case_3 ;;
        4) init_test_env; test_case_4 ;;
        5) init_test_env; test_case_5 ;;
        6) init_test_env; test_case_6 ;;
        7) init_test_env; test_case_7 ;;
        8) init_test_env; test_case_8 ;;
        all)
            init_test_env
            test_case_1
            test_case_2
            test_case_3
            test_case_4
            test_case_5
            test_case_6
            log_info "所有基础测试完成!"
            ;;
        fault)
            init_test_env
            test_case_7
            test_case_8
            log_info "容错测试完成!"
            ;;
        clean) clean_test_data ;;
        status) check_status ;;
        help|*) show_help ;;
    esac
}

main "$@"
