### **Tutorial 2: VMs and Assignment Hints**

**Yuanming Ren** (ymren@cse.cuhk.edu.hk)

\* The Chinese University of Hong Kong

CSCI5550

### **Agenda**

- Ø VM Management
- Ø Assignment hints
- Ø Demo

#### **VM Management**

- Ø VM Management
  - VM Overview
  - Access CSE network
  - Connect to VMs
  - Transfer files among VMs
  - VM configurations
    - /etc/hostname
    - /etc/hosts
    - ssh configurations

#### **VM Overview**

- Ø Each group has three VMs
- Ø VM Overview
  - OS: Ubuntu 22.04 LTS
  - Only VM [a] can access the external network, can be connected by SSH
  - VM [a], VM[b], VM[c] forms a small intra-net

![](_page_3_Figure_6.jpeg)

#### **Access CSE Network**

- Ø Inside CSE network
  - VM can only be accessed inside CSE network
    - CSE Lab (SHB 123/924), or via CSE VPN (Using OpenVPN), or CSE gateway
- Ø In CSE lab or using CSE VPN
  - Support both HTTP and SSH
  - Can directly access CSE website or SSH to CSE machine
- Ø Using CSE gateway
  - Can directly support SSH
    - **ssh <username>@gw.cse.cuhk.edu.hk**

#### **Connect to VMs**

- Ø Only VM [a] can be accessed from external via SSH using the eth1 of VM[a]
  - VM [b] and VM [c] can be connected from VM [a] by the intra-net
  - Default account and password for each VM
    - USER: **csci5550**, PWD: **csci5550@2025**
  - **We will send you the VM login by individual emails**
- Ø Modify the password immediately
  - Make sure that your VMs can NOT be accessed by others!
- Ø SSH to VM [a] within CSE network
  - **\$ ssh -p 140xx csci5550@projgw.cse.cuhk.edu.hk**
- Ø SSH between VM [a|b|c]
  - **\$ ssh 10.0.xx.4**, **ssh 10.0.xx.5**, **ssh 10.0.xx.6**

![](_page_5_Figure_12.jpeg)

#### **Transfer files among VMs**

- Ø Between external and VM [a]
  - A single file mycode.c
    - to VM [a]: **scp -P 140xx mycode.c csci5550@projgw.cse.cuhk.edu.hk:~/**
    - to external: **scp -P 140xx csci5550@projgw.cse.cuhk.edu.hk:~/mycode.c mycode.c**
  - A directory mydir
    - to VM [a]: **\$ scp -P 140xx –r mydir csci5550@projgw.cse.cuhk.edu.hk:~/**
    - to external: **\$ scp –P 140xx -r csci5550@projgw.cse.cuhk.edu.hk:~/mydir mydir/**
- Ø Between VM [a|b|c]
  - A single file mycode.c from VM [a] to VM [b]
    - **\$ scp mycode.c csci5550@10.0.xx.5:~/**
  - A directory mydir
    - **\$ scp -r mydir csci5550@10.0.xx.5:~/**

#### **VM Configurations: hostname**

- Ø Change VM hostname from csci5550 to vm1, vm2, vm3
  - So we can better identify different VMs
- Ø On each VM
  - **\$ sudo vim /etc/hostname**
    - Change your VM names in VM[a|b|c] from csci5550 to vm1, vm2, or vm3, respectively
  - **\$ sudo vim /etc/hosts**
    - Also change "127.0.0.1 csci5550" to "127.0.0.1 vm1" (on VM[a], for example)
  - **\$ sudo reboot**
    - Reboot the VM
- Ø The cmdline prompt becomes
  - csci5550@vm1 (on VM [a]), instead of csci5550@csci5550

#### **VM Configurations: hosts**

- Ø Map the IP addresses to vm1, vm2, and vm3
- Ø On each VM
  - **\$ sudo vim /etc/hosts**
    - Add three entries: "10.0.xx.4 vm1", "10.0.xx.5 vm2", "10.0.xx.6 vm3"
  - Now you can ssh using vm1, vm2, and vm3 instead of IP addresses
    - e.g., **\$ ssh csci5550@vm2**
    - e.g., **\$ scp mycode.c csci5550@vm2:~/**

#### **VM Configurations: ssh keys**

- Ø To use SSH without always entering passwords
- Ø On each VM
  - **\$ ssh-keygen**
    - Press Enter for all queries
    - Generate the public key of SSH
  - **\$ ssh-copy-id vm1**
    - Transfer the public key to other VMs
  - **\$ ssh-copy-id vm2**
  - **\$ ssh-copy-id vm3**
- Ø To verify
  - Try **\$ ssh vm2** to see whether we need to enter the password

#### **VM Configurations: Others**

- Ø Use another user (optional)
  - You can also add another user instead of using csci5550
    - **\$ sudo adduser myfs**: Add a user called "myfs"
    - **\$ sudo usermod -aG sudo myfs**: Provide the root privilege to the user "myfs"
    - **\$ su myfs**: Change to user "myfs"
  - Note that you should configure the ssh keys again for the new user

#### **Assignment Hints**

- Ø Assignment: MYFS
  - Overview
  - Build connections
  - Writing files
  - Reading files
  - Notes on the marking scheme

![](_page_11_Figure_7.jpeg)

#### **Assignment Overview**

- Ø Extend BBFS to MYFS
  - In BBFS, the actual data is written to a directory called the "root directory"
  - From local FS to distributed FS
    - Distribute data across n storage nodes
    - Actual data is written to n directories in n nodes
    - Based on socket programming
  - Support write and read operations
    - Write files: evenly divide into n-1 fragments and create parity files
    - Read large files: read from any n-1 nodes

![](_page_12_Picture_10.jpeg)

![](_page_12_Figure_11.jpeg)

### **Build connections (1/3)**

- Ø Build connections between the client and n servers
  - Start n servers first
    - You can use ssh commands to start the servers on the storage nodes, for example, to run a server on VM [b] and let it listens to a specific port number:

```
$ ssh vm2 "cd myfs; ./server <port> <directory>"
```

- Each server calls **socket(), bind(), listen(),** and waits at **accept()**
- Start the client (modified BBFS code)
  - In the **main()** function, build n connections to the n servers respectively. Remember to save the sockets for future use.
  - Each server is identified by an <IP address, port> pair
  - It will call **socket()** and **connect()** for n times each

## **Build connections (2/3)**

- Ø Build connections between the client and n servers
  - Example for the server side (use a new c file, i.e., server.c)

```
int main(int argc, char** argv) {
 …
 prepare for the server; // socket(), bind(), listen(), accept()
 while (1) {
 wait for client request; // recv()
 perform file read/write; // pwrite(), pread()
 send response; // send()
 }
 …
}
```

### **Build connections (3/3)**

- Ø Build connections between the client and n servers
  - Example for the client side

```
void init_myfs(int argc, char** argv) {
 start connections to n servers; // socket(), connect()
 save the sockets in private data;
}
int main(int argc, char** argv) {
 …
 init_myfs(argc, argv); // Extract arguments that you're interested in, if needed
 …
 fuse_stat = fuse_main(argc, argv, &bb_oper, bb_data);
 …
}
```

- Simply modifying **bbfs.c** is OK
  - You can also implement the client code outside

## **Writing files (1/3)**

- Ø Workflow of writing files
  - **bb\_write()** is called
  - We prepare n data fragments to each server
    - Data is divided into n-1 fragments. We calculate the parity from these fragments by XOR.
  - Send the data fragments to n servers by **send()**
  - Wait for responses from each server by **recv()**
  - Finally return the status of data write as the return value of bb\_write()

![](_page_16_Figure_8.jpeg)

## **Writing files (2/3)**

#### Ø Notes

- Assumption: all servers work normally when you write data
- File metadata is stored in the local machine running MYFS

n = 3

## **Writing files (3/3)**

- Ø Example of code modification
  - Replace the **pwrite()** function with your own implementation

```
int myfs_write(const char *path, const char *buf, size_t size, off_t offset) {
 // TODO
}
int bb_write(const char *path, const char *buf, size_t size, off_t offset,
 struct fuse_file_info *fi)
{
 int retstat = 0;
 log_msg("\nbb_write(path=\"%s\", buf=0x%08x, size=%d, offset=%lld, fi=0x%08x)\n",
 path, buf, size, offset, fi
 );
 log_fi(fi);
 return log_syscall("myfs_write", myfs_write(path, buf, size, offset), 0);
}
```

## **Reading files (1/4)**

- Ø Workflow of reading files
  - **bb\_read()** is called
  - Send requests to the servers by **send()**
  - Wait for responses from each server by **recv()**
    - If a server is down, **recv()** will return 0. We need to choose other servers to read the data
  - Prepare data before returning
    - If the retrieved data includes parity files, use XOR to compute the original lost data
  - Return the original data

![](_page_19_Figure_9.jpeg)

# **Reading files (2/4)**

- Ø Code modification
  - Replace **pread()** with your own implementation
    - Example: Similar to the slide in "Writing files (3/3)"
- Ø Note
  - NO need to implement failure recovery
    - It means you don't need to recover all data stored in the failed node

#### **Reading files (3/4)**

- Ø Notes for reading large files (e.g., 200MiB)
  - You can use Memory-mapped I/O instead of reading the whole file into the memory
    - Mapping the memory addresses to the file offsets
    - Reading the memory addresses in order to read file contents
  - Header file:
    - **sys/mman.h**
  - Syntax: Creates and deletes the memory mapping

```
• void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset); 
• int munmap(void *addr, size_t length);
```

### **Reading files (4/4)**

- Ø An example of memory-mapped I/O
  - Open the file, get the file size, create the memory mapping, and read data
  - Some other important functions
    - lseek(): Seek to the end of file can get the offset of the end of file, i.e., the file size
    - posix\_fadvise(): Tell the file system that the process will need the file content later

```
int ifd = open("file.dat", O_RDONLY);
if (ifd == -1) {
 fprintf(stderr, "ERR: file doesn't exist\n");
 exit(-1);
}
// determine the size of a file
uint64_t size = lseek(ifd, 0, SEEK_END);
posix_fadvise(ifd, 0, size, POSIX_FADV_WILLNEED);
// mmap file in read-only
uint8_t* data = (uint8_t*)mmap(0, size, PROT_READ, MAP_SHARED, ifd, 0);
// Read file data directly in the "data" array!
munmap(data, size);
close(ifd);
```

#### **Test Performance**

- Ø Test the read / write performance of your implementation
  - Use **gettimeofday()** to get the system time before & after the operation
    - Results are in microseconds
  - Header
    - **sys/time.h**
  - Syntax
    - **int gettimeofday(struct timeval \*restrict tv, struct timezone \*restrict tz);**

```
struct timeval stime, etime; // start time, end time
gettimeofday(&stime, NULL); // tz is not used for now; see "man gettimeofday"
// Do something ...
gettimeofday(&etime, NULL);
double time_in_seconds = 
 (double)((etime.tv_sec + etime.tv_usec / 1000000.0) -
 (stime.tv_sec + stime.tv_usec / 1000000.0));
```

### **Optimizations (Optional)**

- Ø Merge small write requests to large requests
  - From 4 KiB small writes to larger writes to reduce the network overhead
- Ø Multi-threading for read / write
  - Send requests to n servers in parallel instead of sending one by one
- Ø We encourage other optimizations that makes your MYFS faster!
  - You don't need to strictly follow the examples in the slides

#### **Install Packages on Offline Machines**

- Ø Normally on an online machine, you can install with **apt-get install**
  - Suppose you want to install package <**libpkg**>
  - **apt-get install libpkg**
- Ø To install packages on a VM **without** network connection
  - First, on an **online** machine, find the dependencies of **libpkg** via **apt show**
    - **apt show libpkg**
  - Download the dependencies via **apt-get –d**
    - **apt-get install –d libpkg**
  - By default, the packages as well as dependencies will be stored at:
    - **/var/cache/apt/archives/**
  - Copy the packages (libpkg) as well as the dependencies to the offline machines
  - On the **offline** machines, install the packages with **dpkg –I**
    - **dpkg –i libpkg <dependencies>**

#### **Notes of Marking Scheme**

- Ø Parameters: n=3
  - VM [a] as the client, VMs [b] and [c] for servers
  - A "node" is actually a server process
    - VM [b] runs two server processes, VM [c] runs one server process, totally 3 processes.
    - Each process works on an independent directory
- VM [a]: 10.0.xx.4 Ø The metadata is kept on the local machine at the client side, i.e., VM [a]

![](_page_26_Figure_7.jpeg)

VM [c]: 10.0.xx.6

#### **Demo, Q & A**

- Ø VM Management
- Ø Assignment