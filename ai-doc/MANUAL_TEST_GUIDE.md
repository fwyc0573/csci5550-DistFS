# DistFS Manual Test Guide

## Overview

This guide provides step-by-step instructions for manually starting, testing, and managing the DistFS distributed file system across 3 virtual machines:

- **VM-a (10.0.52.4)**: FUSE client
- **VM-b (10.0.52.5)**: Storage nodes 0 & 1
- **VM-c (10.0.52.6)**: Storage node 2 (parity)

---

## 1. Starting Storage Nodes Manually

### Prerequisites

- Compiled binaries: `distfs-storage` binary must exist at `/home/csci5550/Desktop/csci5550-DistFS/DistFS/release/distfs-storage`
- Remote directories must be created with data subdirectories
- SSH key-based authentication must be configured between VMs

### 1.1 Deploy Binaries to Remote VMs

From **VM-a**, deploy the compiled storage node binary:

```bash
# Deploy to VM-b
scp /home/csci5550/Desktop/csci5550-DistFS/DistFS/release/distfs-storage csci5550@10.0.52.5:~/distfs/node0/
scp /home/csci5550/Desktop/csci5550-DistFS/DistFS/release/distfs-storage csci5550@10.0.52.5:~/distfs/node1/

# Deploy to VM-c
scp /home/csci5550/Desktop/csci5550-DistFS/DistFS/release/distfs-storage csci5550@10.0.52.6:~/distfs/node2/
```

### 1.2 Setup Remote Directories

From **VM-a**, create data directories on remote VMs:

```bash
# On VM-b
ssh csci5550@10.0.52.5 "mkdir -p ~/distfs/node0/data ~/distfs/node1/data"

# On VM-c
ssh csci5550@10.0.52.6 "mkdir -p ~/distfs/node2/data"
```

### 1.3 Start Storage Node 0 on VM-b (Port 9000)

```bash
ssh csci5550@10.0.52.5 "cd ~/distfs/node0 && nohup ./distfs-storage 9000 > storage-9000.log 2>&1 &"
```

Wait 1-2 seconds, then verify:

```bash
ssh csci5550@10.0.52.5 "ps aux | grep 'distfs-storage 9000' | grep -v grep"
```

Expected output: Process line showing `./distfs-storage 9000`

### 1.4 Start Storage Node 1 on VM-b (Port 9001)

```bash
ssh csci5550@10.0.52.5 "cd ~/distfs/node1 && nohup ./distfs-storage 9001 > storage-9001.log 2>&1 &"
```

Verify:

```bash
ssh csci5550@10.0.52.5 "ps aux | grep 'distfs-storage 9001' | grep -v grep"
```

### 1.5 Start Storage Node 2 on VM-c (Port 9002 - Parity Node)

**Option A: Using SSH (non-interactive)**

```bash
ssh csci5550@10.0.52.6 "cd ~/distfs/node2 && nohup ./distfs-storage 9002 > storage-9002.log 2>&1 &"
```

**Option B: Interactive SSH (recommended for first-time verification)**

```bash
ssh csci5550@10.0.52.6
```

Then on **VM-c**, execute:

```bash
cd ~/distfs/node2
./distfs-storage 9002 &
```

Press Enter to return to shell, then type `exit` to logout.

Verify from **VM-a**:

```bash
ssh csci5550@10.0.52.6 "ps aux | grep 'distfs-storage 9002' | grep -v grep"
```

### 1.6 Verify All Nodes are Running

```bash
echo "=== Node 0 (VM-b:9000) ===" && \
ssh csci5550@10.0.52.5 "ps aux | grep 'distfs-storage 9000' | grep -v grep" && \
echo "" && \
echo "=== Node 1 (VM-b:9001) ===" && \
ssh csci5550@10.0.52.5 "ps aux | grep 'distfs-storage 9001' | grep -v grep" && \
echo "" && \
echo "=== Node 2 (VM-c:9002) ===" && \
ssh csci5550@10.0.52.6 "ps aux | grep 'distfs-storage 9002' | grep -v grep"
```

All three commands should return process information without errors.

---

## 2. Starting the FUSE Client on VM-a

### Prerequisites

- All 3 storage nodes must be running (see Section 1)
- FUSE 2.9.x libraries must be installed
- Compiled FUSE client binary: `/home/csci5550/Desktop/csci5550-DistFS/DistFS/release/distfs-fuse`

### 2.1 Prepare Mount Point and Metadata Directory

On **VM-a**, execute:

```bash
cd /home/csci5550/Desktop/csci5550-DistFS/DistFS/test
mkdir -p mountdir rootdir
```

### 2.2 Unmount Any Existing FUSE Mount (if applicable)

```bash
fusermount -uz mountdir 2>/dev/null || echo "No existing mount"
```

### 2.3 Start FUSE Client

```bash
cd /home/csci5550/Desktop/csci5550-DistFS/DistFS/test
../release/distfs-fuse rootdir/ mountdir/
```

**Note**: This command will block the terminal. The FUSE client is now running.

### 2.4 Verify FUSE is Mounted (from another terminal)

Open a **new terminal** on VM-a and execute:

```bash
mount | grep distfs-fuse
```

Expected output:

```
distfs-fuse on /home/csci5550/Desktop/csci5550-DistFS/DistFS/test/mountdir type fuse.distfs-fuse (rw,...)
```

### 2.5 List Files in FUSE Filesystem

```bash
ls -la /home/csci5550/Desktop/csci5550-DistFS/DistFS/test/mountdir/
```

Should show an empty directory initially.

### 2.6 Stop FUSE Client

In the **terminal where FUSE is running**, press `Ctrl+C` or from another terminal:

```bash
fusermount -uz /home/csci5550/Desktop/csci5550-DistFS/DistFS/test/mountdir
```

---

## 3. Stopping a Storage Node (Fault Tolerance Testing)

### 3.1 Stop Node 0 (VM-b, Port 9000)

**Graceful termination (wait for in-flight operations)**:

```bash
ssh csci5550@10.0.52.5 "kill -TERM $(pgrep -f 'distfs-storage 9000')"
```

**Immediate termination**:

```bash
ssh csci5550@10.0.52.5 "pkill -f 'distfs-storage 9000'"
```

### 3.2 Stop Node 1 (VM-b, Port 9001)

**Graceful termination**:

```bash
ssh csci5550@10.0.52.5 "kill -TERM $(pgrep -f 'distfs-storage 9001')"
```

**Immediate termination**:

```bash
ssh csci5550@10.0.52.5 "pkill -f 'distfs-storage 9001'"
```

### 3.3 Stop Node 2 (VM-c, Port 9002 - Parity Node)

**Graceful termination**:

```bash
ssh csci5550@10.0.52.6 "kill -TERM $(pgrep -f 'distfs-storage 9002')"
```

**Immediate termination**:

```bash
ssh csci5550@10.0.52.6 "pkill -f 'distfs-storage 9002'"
```

### 3.4 Verify Node is Stopped

```bash
ssh csci5550@10.0.52.5 "ps aux | grep 'distfs-storage 9000' | grep -v grep"
```

Should return no output (process no longer running).

### 3.5 Restart a Stopped Node

Use the same commands as in Section 1 to restart. For example, to restart Node 0:

```bash
ssh csci5550@10.0.52.5 "cd ~/distfs/node0 && nohup ./distfs-storage 9000 > storage-9000.log 2>&1 &"
```

---

## 4. Monitoring and Diagnostics

### 4.1 Check Storage Node Logs

**View Node 0 logs**:

```bash
ssh csci5550@10.0.52.5 "tail -f ~/distfs/node0/storage-9000.log"
```

**View Node 1 logs**:

```bash
ssh csci5550@10.0.52.5 "tail -f ~/distfs/node1/storage-9001.log"
```

**View Node 2 logs**:

```bash
ssh csci5550@10.0.52.6 "tail -f ~/distfs/node2/storage-9002.log"
```

### 4.2 Check Stored Fragments

**List fragments on Node 0**:

```bash
ssh csci5550@10.0.52.5 "ls -lh ~/distfs/node0/data/ | head -20"
```

**Count total fragments on Node 0**:

```bash
ssh csci5550@10.0.52.5 "ls ~/distfs/node0/data/ | wc -l"
```

**Count fragments for a specific file**:

```bash
ssh csci5550@10.0.52.5 "ls ~/distfs/node0/data/ | grep 'test_4mb_1' | wc -l"
```

### 4.3 Check Port Availability

Verify if a port is in use before starting a node:

```bash
ssh csci5550@10.0.52.5 "ss -tlnp | grep 9000"
```

If the port is already bound, kill the existing process:

```bash
ssh csci5550@10.0.52.5 "fuser -k 9000/tcp"
```

---

## 5. Running Automated Tests

Once the cluster is running, use the automated test script:

### 5.1 Check Cluster Status

```bash
cd /home/csci5550/Desktop/csci5550-DistFS/DistFS
./scripts/run_tests.sh status
```

### 5.2 Run Individual Tests

```bash
# Test 1: Write 10 × 4 MiB files
./scripts/run_tests.sh 1

# Test 2: Write 40 MiB file
./scripts/run_tests.sh 2

# Test 3: Write 400 MiB file
./scripts/run_tests.sh 3

# Test 4: Read 4 MiB file
./scripts/run_tests.sh 4

# Test 5: Read 40 MiB file
./scripts/run_tests.sh 5

# Test 6: Read 400 MiB file
./scripts/run_tests.sh 6

# Test 7: Fault tolerance - read with 1 node down (4 MiB)
./scripts/run_tests.sh 7

# Test 8: Fault tolerance - read with 1 node down (400 MiB)
./scripts/run_tests.sh 8
```

### 5.3 Run All Basic Tests (1-6)

```bash
./scripts/run_tests.sh all
```

### 5.4 Run Fault Tolerance Tests (7-8)

```bash
./scripts/run_tests.sh fault
```

### 5.5 Clean Test Data

```bash
./scripts/run_tests.sh clean
```

---

## 6. Typical Test Workflow

### Complete Testing Session

1. **Terminal 1: Start Storage Nodes**

   ```bash
   # Node 0
   ssh csci5550@10.0.52.5 "cd ~/distfs/node0 && nohup ./distfs-storage 9000 > storage-9000.log 2>&1 &"
   sleep 1
   
   # Node 1
   ssh csci5550@10.0.52.5 "cd ~/distfs/node1 && nohup ./distfs-storage 9001 > storage-9001.log 2>&1 &"
   sleep 1
   
   # Node 2
   ssh csci5550@10.0.52.6 "cd ~/distfs/node2 && nohup ./distfs-storage 9002 > storage-9002.log 2>&1 &"
   sleep 1
   ```

2. **Terminal 2: Start FUSE Client**

   ```bash
   cd /home/csci5550/Desktop/csci5550-DistFS/DistFS/test
   ../release/distfs-fuse rootdir/ mountdir/
   ```

3. **Terminal 3: Run Tests**

   ```bash
   cd /home/csci5550/Desktop/csci5550-DistFS/DistFS
   
   # Check status
   ./scripts/run_tests.sh status
   
   # Run tests 1-6
   ./scripts/run_tests.sh all
   
   # For fault tolerance tests, stop a node first
   ssh csci5550@10.0.52.5 "pkill -f 'distfs-storage 9000'"
   
   # Then run fault tolerance tests
   ./scripts/run_tests.sh 7
   ./scripts/run_tests.sh 8
   ```

4. **Cleanup**

   ```bash
   # Terminal 2: Stop FUSE (Ctrl+C or)
   fusermount -uz /home/csci5550/Desktop/csci5550-DistFS/DistFS/test/mountdir
   
   # Terminal 1: Stop all storage nodes
   ssh csci5550@10.0.52.5 "pkill -f distfs-storage"
   ssh csci5550@10.0.52.6 "pkill -f distfs-storage"
   ```

---

## Troubleshooting

### FUSE Mount Fails

- Ensure all 3 storage nodes are running
- Check connectivity: `ping 10.0.52.5 && ping 10.0.52.6`
- Verify port availability: `ssh csci5550@10.0.52.5 "ss -tlnp | grep 900"`

### Storage Node Won't Start

- Check if port is already in use: `ssh csci5550@10.0.52.5 "fuser -k 9000/tcp"`
- Verify binary exists: `ssh csci5550@10.0.52.5 "ls -la ~/distfs/node0/distfs-storage"`
- Check data directory permissions: `ssh csci5550@10.0.52.5 "ls -ld ~/distfs/node0/data"`

### File Operations Hang

- Ensure FUSE client is running in single-threaded mode (`-s` flag added automatically)
- Check logs for socket errors: `ssh csci5550@10.0.52.5 "tail ~/distfs/node0/storage-9000.log"`

### SSH Connection Issues

- Verify passwordless SSH is configured: `ssh-copy-id csci5550@10.0.52.5`
- Test SSH directly: `ssh csci5550@10.0.52.5 "echo OK"`
