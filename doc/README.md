## Check status

```bash
cd DistFS

./scripts/run_tests.sh clean
./scripts/run_tests.sh status
```


## Running Tests

```bash

ssh csci5550@10.0.52.5
cd ~/distfs/node0
./distfs-storage 9000 &

ssh csci5550@10.0.52.5
cd ~/distfs/node1
./distfs-storage 9001 &

ssh csci5550@10.0.52.6
cd ~/distfs/node2
./distfs-storage 9002 &


cd /home/csci5550/Desktop/csci5550-DistFS/DistFS/test
fusermount -uz mountdir 2>/dev/null || echo "No existing mount"
rm -rf mountdir rootdir
mkdir -p mountdir rootdir
../release/distfs-fuse rootdir/ mountdir/


cd /home/csci5550/Desktop/csci5550-DistFS/DistFS

# All basic tests (1-6)
time ./scripts/run_tests.sh all

# Individual tests
time ./scripts/run_tests.sh 1      # Write 10×4 MiB
time ./scripts/run_tests.sh 2      # Write 40 MiB
time ./scripts/run_tests.sh 3      # Write 400 MiB
time ./scripts/run_tests.sh 4      # Read 4 MiB
time ./scripts/run_tests.sh 5      # Read 40 MiB
time ./scripts/run_tests.sh 6      # Read 400 MiB

# Fault tolerance (requires manual node stop)

ssh csci5550@10.0.52.6 "pkill -f 'distfs-storage 9002'"

time ./scripts/run_tests.sh 7      # Read 4 MiB with 1 node down
time ./scripts/run_tests.sh 8      # Read 400 MiB with 1 node down
```
