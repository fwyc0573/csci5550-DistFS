#include <bits/stdc++.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
using namespace std;

#define BLOCK_SIZE 4096

int main(int argc, char* argv[])
{
    string fileName(argv[1]);
    int blockNumber = stoi(argv[2]);
    int fd = open(fileName.c_str(), O_RDONLY);
    if (fd == -1) {
        perror("Error opening file");
        return 1;
    }
    char buffer[BLOCK_SIZE * blockNumber];
    printf("Memory address of buffer: %p\n", (void*)buffer);
    memset(buffer, 0, BLOCK_SIZE * blockNumber);
    for (int i = 0; i < blockNumber; i++) {
        int bytesRead = pread(fd, buffer + BLOCK_SIZE * i, BLOCK_SIZE, BLOCK_SIZE * i);
        if (bytesRead == -1) {
            perror("Error reading file");
            close(fd);
            return 1;
        }
    }
    close(fd);
    fstream file;
    file.open("readResult.txt", ios::out | ios::binary);
    file.write(buffer, BLOCK_SIZE * blockNumber);
    file.close();
    return 0;
}