#!/bin/bash

# DistFS Cluster Startup Script
# Usage: ./run_cluster.sh [local|remote]
# - local: Run all nodes on localhost for development testing
# - remote: Deploy to actual cluster VMs (VM-b: 10.0.52.5, VM-c: 10.0.52.6)

set -e

MODE="${1:-local}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

# VM Configuration
VM_A="10.0.52.4"  # Client (FUSE)
VM_B="10.0.52.5"  # Storage nodes 0 & 1
VM_C="10.0.52.6"  # Storage node 2 (parity)
SSH_USER="csci5550"

# Port Configuration
PORT_NODE0=9000
PORT_NODE1=9001
PORT_NODE2=9002

echo "=== DistFS Cluster Startup (mode: $MODE) ==="
echo "Project directory: $PROJECT_DIR"

# Build project if needed
build_project() {
    if [ ! -f "$PROJECT_DIR/release/distfs-fuse" ] || [ ! -f "$PROJECT_DIR/release/distfs-storage" ]; then
        echo "=== Building project ==="
        cd "$PROJECT_DIR"
        rm -rf build
        mkdir -p build
        cd build
        cmake ..
        make -j4
        echo "=== Build complete ==="
    else
        echo "=== Binaries already exist, skipping build ==="
    fi
}

# Stop all storage nodes
stop_storage_nodes() {
    echo "=== Stopping storage nodes ==="
    if [ "$MODE" == "local" ]; then
        pkill -f 'distfs-storage 900' 2>/dev/null || true
    else
        ssh ${SSH_USER}@${VM_B} "pkill -f 'distfs-storage ${PORT_NODE0}'" 2>/dev/null || true
        ssh ${SSH_USER}@${VM_B} "pkill -f 'distfs-storage ${PORT_NODE1}'" 2>/dev/null || true
        ssh ${SSH_USER}@${VM_C} "pkill -f 'distfs-storage ${PORT_NODE2}'" 2>/dev/null || true
    fi
    sleep 1
}

# Unmount FUSE if mounted
unmount_fuse() {
    echo "=== Unmounting FUSE ==="
    fusermount -uz "$PROJECT_DIR/test/mountdir" 2>/dev/null || true
}

# Local mode: run all storage nodes on localhost
run_local() {
    echo "=== Running in LOCAL mode ==="
    
    # Create local data directories
    mkdir -p "$PROJECT_DIR/test/node0/data"
    mkdir -p "$PROJECT_DIR/test/node1/data"
    mkdir -p "$PROJECT_DIR/test/node2/data"
    mkdir -p "$PROJECT_DIR/test/mountdir"
    mkdir -p "$PROJECT_DIR/test/rootdir"

    # Clean data directories
    rm -rf "$PROJECT_DIR/test/node0/data/"*
    rm -rf "$PROJECT_DIR/test/node1/data/"*
    rm -rf "$PROJECT_DIR/test/node2/data/"*
    rm -f "$PROJECT_DIR/test/distfs.log"

    echo "=== Starting local storage nodes ==="
    cd "$PROJECT_DIR/test/node0" && "$PROJECT_DIR/release/distfs-storage" ${PORT_NODE0} &
    sleep 0.5
    cd "$PROJECT_DIR/test/node1" && "$PROJECT_DIR/release/distfs-storage" ${PORT_NODE1} &
    sleep 0.5
    cd "$PROJECT_DIR/test/node2" && "$PROJECT_DIR/release/distfs-storage" ${PORT_NODE2} &
    sleep 1

    echo "Storage nodes started on ports ${PORT_NODE0}, ${PORT_NODE1}, ${PORT_NODE2}"
}

# Remote mode: deploy to actual cluster VMs
run_remote() {
    echo "=== Running in REMOTE mode ==="
    echo "VM-b (${VM_B}): nodes 0 & 1"
    echo "VM-c (${VM_C}): node 2 (parity)"

    # Create remote directories and clean old data
    echo "=== Setting up remote directories ==="
    ssh ${SSH_USER}@${VM_B} "mkdir -p ~/distfs/node0/data ~/distfs/node1/data && rm -rf ~/distfs/node0/data/* ~/distfs/node1/data/*"
    ssh ${SSH_USER}@${VM_C} "mkdir -p ~/distfs/node2/data && rm -rf ~/distfs/node2/data/*"

    # Deploy binaries
    echo "=== Deploying binaries to VMs ==="
    scp "$PROJECT_DIR/release/distfs-storage" ${SSH_USER}@${VM_B}:~/distfs/node0/
    scp "$PROJECT_DIR/release/distfs-storage" ${SSH_USER}@${VM_B}:~/distfs/node1/
    scp "$PROJECT_DIR/release/distfs-storage" ${SSH_USER}@${VM_C}:~/distfs/node2/

    # Start storage nodes
    echo "=== Starting storage nodes ==="
    ssh ${SSH_USER}@${VM_B} "cd ~/distfs/node0 && nohup ./distfs-storage ${PORT_NODE0} > storage-${PORT_NODE0}.log 2>&1 &"
    ssh ${SSH_USER}@${VM_B} "cd ~/distfs/node1 && nohup ./distfs-storage ${PORT_NODE1} > storage-${PORT_NODE1}.log 2>&1 &"
    ssh ${SSH_USER}@${VM_C} "cd ~/distfs/node2 && nohup ./distfs-storage ${PORT_NODE2} > storage-${PORT_NODE2}.log 2>&1 &"
    
    sleep 2
    echo "Storage nodes started:"
    echo "  - Node 0: ${VM_B}:${PORT_NODE0}"
    echo "  - Node 1: ${VM_B}:${PORT_NODE1}"
    echo "  - Node 2: ${VM_C}:${PORT_NODE2}"
}

# Start FUSE client
start_fuse() {
    echo "=== Preparing FUSE client ==="
    mkdir -p "$PROJECT_DIR/test/mountdir"
    mkdir -p "$PROJECT_DIR/test/rootdir"
    rm -f "$PROJECT_DIR/test/distfs.log"

    echo "=== Starting FUSE client ==="
    cd "$PROJECT_DIR/test"
    "$PROJECT_DIR/release/distfs-fuse" rootdir/ mountdir/
}

# Main execution
build_project
stop_storage_nodes
unmount_fuse

if [ "$MODE" == "local" ]; then
    run_local
else
    run_remote
fi

start_fuse

echo ""
echo "=== DistFS cluster is running ==="
echo "Mount point: $PROJECT_DIR/test/mountdir"
echo ""
echo "To unmount: fusermount -uz $PROJECT_DIR/test/mountdir"
echo "To stop storage nodes:"
if [ "$MODE" == "local" ]; then
    echo "  pkill -f 'distfs-storage 900'"
else
    echo "  ssh ${SSH_USER}@${VM_B} 'pkill -f distfs-storage'"
    echo "  ssh ${SSH_USER}@${VM_C} 'pkill -f distfs-storage'"
fi

