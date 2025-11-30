#!/bin/bash
cd MYFS || exit
cd test || exit  
fusermount -uz mountdir/
rm -rf mountdir/* myfs.log
cd ..
rm -rf build
mkdir build
cd build || exit
cmake ..
make
cd ../../ || exit

ssh node1 "pkill -f './myfs-server 8000'"
ssh node1 "pkill -f './myfs-server 8001'"
ssh node2 "pkill -f './myfs-server 8002'"
ssh node2 "pkill -f './myfs-server 8003'"

ssh node1 "rm -rf ~/datanode1/*"
ssh node1 "rm -rf ~/datanode2/*"
ssh node2 "rm -rf ~/datanode3/*"
ssh node2 "rm -rf ~/datanode4/*"

scp -r ./MYFS/release/* node1:~/datanode1
scp -r ./MYFS/release/* node1:~/datanode2
scp -r ./MYFS/release/* node2:~/datanode3
scp -r ./MYFS/release/* node2:~/datanode4

sleep 3

ssh node1 "cd ~/datanode1; rm -rf data; mkdir data; rm -rf *.log; nohup ./myfs-server 8000 > /dev/null 2>&1 &"
ssh node1 "cd ~/datanode2; rm -rf data; mkdir data; rm -rf *.log; nohup ./myfs-server 8001 > /dev/null 2>&1 &"
ssh node2 "cd ~/datanode3; rm -rf data; mkdir data; rm -rf *.log; nohup ./myfs-server 8002 > /dev/null 2>&1 &"
ssh node2 "cd ~/datanode4; rm -rf data; mkdir data; rm -rf *.log; nohup ./myfs-server 8003 > /dev/null 2>&1 &"
sleep 5

echo "Start client"
cd MYFS/test || exit  
fusermount -uz mountdir/
rm -rf mountdir/ myfs.log
mkdir mountdir
../release/myfs-client rootdir/ mountdir/
cp ../release/read ~/CSCI5550/MYFS/test/
cd ~/CSCI5550/MYFS/test/ || exit
sleep 3

ssh node1 "cd ~/datanode1; cat storage-8000.log"
ssh node1 "cd ~/datanode2; cat storage-8001.log"
ssh node2 "cd ~/datanode3; cat storage-8002.log"
ssh node2 "cd ~/datanode4; cat storage-8003.log"