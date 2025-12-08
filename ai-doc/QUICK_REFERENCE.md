# DistFS Quick Reference Card

## Cluster Configuration

| Component | Host | Port | Role |
|-----------|------|------|------|
| FUSE Client | VM-a (10.0.52.4) | N/A | Mount filesystem |
| Node 0 | VM-b (10.0.52.5) | 9000 | Data storage |
| Node 1 | VM-b (10.0.52.5) | 9001 | Data storage |
| Node 2 | VM-c (10.0.52.6) | 9002 | Parity storage |

## Quick Start (from VM-a)

### 1. Start All Storage Nodes

```bash
# Node 0
ssh csci5550@10.0.52.5 "cd ~/distfs/node0 && nohup ./distfs-storage 9000 > storage-9000.log 2>&1 &"

# Node 1
ssh csci5550@10.0.52.5 "cd ~/distfs/node1 && nohup ./distfs-storage 9001 > storage-9001.log 2>&1 &"

# Node 2
ssh csci5550@10.0.52.6 "cd ~/distfs/node2 && nohup ./distfs-storage 9002 > storage-9002.log 2>&1 &"
```

### 2. Start FUSE Client

```bash
cd /home/csci5550/Desktop/csci5550-DistFS/DistFS/test
../release/distfs-fuse rootdir/ mountdir/
```

*(Leave this terminal running)*

### 3. Verify Setup (new terminal)

```bash
# Check mounts
mount | grep distfs-fuse

# Check storage nodes
./scripts/run_tests.sh status

# List files
ls -la mountdir/
```

## Running Tests

```bash
cd /home/csci5550/Desktop/csci5550-DistFS/DistFS

# All basic tests (1-6)
./scripts/run_tests.sh all

# Individual tests
./scripts/run_tests.sh 1      # Write 10×4 MiB
./scripts/run_tests.sh 2      # Write 40 MiB
./scripts/run_tests.sh 3      # Write 400 MiB
./scripts/run_tests.sh 4      # Read 4 MiB
./scripts/run_tests.sh 5      # Read 40 MiB
./scripts/run_tests.sh 6      # Read 400 MiB

# Fault tolerance (requires manual node stop)
./scripts/run_tests.sh 7      # Read 4 MiB with 1 node down
./scripts/run_tests.sh 8      # Read 400 MiB with 1 node down
```

## Node Management

### Check Status

```bash
# All nodes
./scripts/run_tests.sh status

# Individual node
ssh csci5550@10.0.52.5 "ps aux | grep 'distfs-storage 9000' | grep -v grep"
```

### Stop a Node

```bash
# Stop Node 0
ssh csci5550@10.0.52.5 "pkill -f 'distfs-storage 9000'"

# Stop Node 1
ssh csci5550@10.0.52.5 "pkill -f 'distfs-storage 9001'"

# Stop Node 2
ssh csci5550@10.0.52.6 "pkill -f 'distfs-storage 9002'"
```

### Restart a Node

```bash
# Restart Node 0
ssh csci5550@10.0.52.5 "cd ~/distfs/node0 && nohup ./distfs-storage 9000 > storage-9000.log 2>&1 &"
```

## Monitor Performance

```bash
# Watch Node 0 logs in real-time
ssh csci5550@10.0.52.5 "tail -f ~/distfs/node0/storage-9000.log"

# Count fragments on Node 0
ssh csci5550@10.0.52.5 "ls ~/distfs/node0/data | wc -l"

# List fragments for specific file
ssh csci5550@10.0.52.5 "ls ~/distfs/node0/data | grep 'test_4mb_1'"
```

## Cleanup

```bash
# Unmount FUSE
fusermount -uz /home/csci5550/Desktop/csci5550-DistFS/DistFS/test/mountdir

# Stop all storage nodes
ssh csci5550@10.0.52.5 "pkill -f distfs-storage"
ssh csci5550@10.0.52.6 "pkill -f distfs-storage"

# Clean test data
./scripts/run_tests.sh clean
```

## Compilation

```bash
cd /home/csci5550/Desktop/csci5550-DistFS/DistFS
rm -rf build
mkdir build && cd build
cmake ..
make -j4
```

## Directory Paths

```
DistFS Root:  /home/csci5550/Desktop/csci5550-DistFS/DistFS
Test Dir:     /home/csci5550/Desktop/csci5550-DistFS/DistFS/test
Mount Point:  /home/csci5550/Desktop/csci5550-DistFS/DistFS/test/mountdir
Binaries:     /home/csci5550/Desktop/csci5550-DistFS/DistFS/release/
Test Script:  /home/csci5550/Desktop/csci5550-DistFS/DistFS/scripts/run_tests.sh
```

## Key Metrics

| Metric | Value |
|--------|-------|
| Write 4 MiB | 0.6-0.8s |
| Write 40 MiB | 6.6s |
| Write 400 MiB | 67s |
| Read 4 MiB | 0.3s |
| Read 40 MiB | 1.8s |
| Read 400 MiB | 19.5s |
| Data Distribution | 2-node + 1-parity (XOR) |
| Fault Tolerance | 1-node failure |

## Test Results Summary

| Test | Size | Result | Duration |
|------|------|--------|----------|
| Test 1 | 10×4 MiB | ✅ PASS | 7s |
| Test 2 | 40 MiB | ✅ PASS | 6.6s |
| Test 3 | 400 MiB | ✅ PASS | 67s |
| Test 4 | 4 MiB | ✅ PASS | 0.3s |
| Test 5 | 40 MiB | ✅ PASS | 1.8s |
| Test 6 | 400 MiB | ✅ PASS | 19.5s |

## Troubleshooting

**FUSE won't mount**: Ensure all 3 storage nodes are running

```bash
./scripts/run_tests.sh status
```

**Storage node won't start**: Check if port is already in use

```bash
ssh csci5550@10.0.52.5 "ss -tlnp | grep 9000"
```

**Slow performance**: Check network connectivity and node logs

```bash
ssh csci5550@10.0.52.5 "tail ~/distfs/node0/storage-9000.log"
```

**File data incomplete**: Try stopping and restarting FUSE client

```bash
fusermount -uz mountdir/
../release/distfs-fuse rootdir/ mountdir/
```

---

For detailed instructions, see `MANUAL_TEST_GUIDE.md`
