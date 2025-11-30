#!/bin/bash

# DistFS Cluster Startup Script
# Usage: ./run_cluster.sh [local|remote]
# - local: Run all nodes on localhost for development testing
# - remote: Deploy to actual cluster nodes (node1, node2)

set -e

MODE="${1:-local}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

echo "=== DistFS Cluster Startup (mode: $MODE) ==="
echo "Project directory: $PROJECT_DIR"

# Build project if needed
if [ ! -f "$PROJECT_DIR/release/distfs-fuse" ] || [ ! -f "$PROJECT_DIR/release/distfs-storage" ]; then
    echo "=== Building project ==="
    cd "$PROJECT_DIR"
    rm -rf build
    mkdir -p build
    cd build
    cmake ..
    make -j4
    echo "=== Build complete ==="
fi

# Unmount any existing mount
cd "$PROJECT_DIR/test"
fusermount -uz mountdir/ 2>/dev/null || true
rm -f distfs.log
mkdir -p mountdir rootdir

if [ "$MODE" == "local" ]; then
    # Local mode: run all storage nodes on localhost
    echo "=== Stopping existing local storage nodes ==="
    pkill -f 'distfs-storage 800' 2>/dev/null || true
    sleep 1

    # Create local data directories
    mkdir -p "$PROJECT_DIR/test/node0/data"
    mkdir -p "$PROJECT_DIR/test/node1/data"
    mkdir -p "$PROJECT_DIR/test/node2/data"

    # Clean data directories
    rm -rf "$PROJECT_DIR/test/node0/data/"*
    rm -rf "$PROJECT_DIR/test/node1/data/"*
    rm -rf "$PROJECT_DIR/test/node2/data/"*

    echo "=== Starting local storage nodes ==="
    cd "$PROJECT_DIR/test/node0" && "$PROJECT_DIR/release/distfs-storage" 8000 &
    sleep 0.5
    cd "$PROJECT_DIR/test/node1" && "$PROJECT_DIR/release/distfs-storage" 8001 &
    sleep 0.5
    cd "$PROJECT_DIR/test/node2" && "$PROJECT_DIR/release/distfs-storage" 8002 &
    sleep 1

    echo "=== Starting FUSE client ==="
    cd "$PROJECT_DIR/test"
    "$PROJECT_DIR/release/distfs-fuse" rootdir/ mountdir/

else
    # Remote mode: deploy to actual cluster nodes
    echo "=== Stopping existing storage nodes ==="
    ssh node1 "pkill -f 'distfs-storage 8000'" 2>/dev/null || true
    ssh node1 "pkill -f 'distfs-storage 8001'" 2>/dev/null || true
    ssh node2 "pkill -f 'distfs-storage 8002'" 2>/dev/null || true

    echo "=== Cleaning remote data directories ==="
    ssh node1 "rm -rf ~/datanode1/* ~/datanode2/*"
    ssh node2 "rm -rf ~/datanode3/*"

    ssh node1 "mkdir -p ~/datanode1/data ~/datanode2/data"
    ssh node2 "mkdir -p ~/datanode3/data"

    echo "=== Deploying binaries ==="
    scp "$PROJECT_DIR/release/distfs-storage" node1:~/datanode1/
    scp "$PROJECT_DIR/release/distfs-storage" node1:~/datanode2/
    scp "$PROJECT_DIR/release/distfs-storage" node2:~/datanode3/

    sleep 2

    echo "=== Starting storage nodes ==="
    ssh node1 "cd ~/datanode1 && nohup ./distfs-storage 8000 > /dev/null 2>&1 &"
    ssh node1 "cd ~/datanode2 && nohup ./distfs-storage 8001 > /dev/null 2>&1 &"
    ssh node2 "cd ~/datanode3 && nohup ./distfs-storage 8002 > /dev/null 2>&1 &"

    sleep 3

    echo "=== Starting FUSE client ==="
    cd "$PROJECT_DIR/test"
    "$PROJECT_DIR/release/distfs-fuse" rootdir/ mountdir/
fi

echo "=== DistFS cluster is running ==="
echo "Mount point: $PROJECT_DIR/test/mountdir"
echo ""
echo "To unmount: fusermount -uz $PROJECT_DIR/test/mountdir"

