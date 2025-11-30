#include <bits/stdc++.h>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

using namespace std;

#define HASH_SIZE 32
#define MAX_BUFFER_SIZE 1 * 1024 * 1024

void appendHex(std::string& str, char ch)
{
    std::ostringstream oss;
    oss << std::hex << std::setw(2) << std::setfill('0') << (static_cast<int>(ch) & 0xff);
    str += oss.str();
}

bool recv(int socket_fd, char* data, int& dataSize)
{
    int recvd = 0, len = 0;
    if (read(socket_fd, (char*)&len, sizeof(int)) == 0) {
        return false;
    }
    while (recvd < len) {
        recvd += read(socket_fd, data + recvd, len - recvd);
    }
    dataSize = len;
    return true;
}

bool send(int socket_fd, char* data, int dataSize)
{
    if (write(socket_fd, (char*)&dataSize, sizeof(int)) == 0) {
        return false;
    }
    int sendSize = 0;
    while (sendSize < dataSize) {
        sendSize += write(socket_fd, data + sendSize, dataSize - sendSize);
    }
    return true;
}

void removeChar(std::string& str, char charToRemove)
{
    str.erase(std::remove(str.begin(), str.end(), charToRemove), str.end());
}

int main(int argc, char* argv[])
{
    const int OP_READ_TYPE = 1;
    const int OP_WRITE_TYPE = 2;
    const int OP_DELETE_TYPE = 3;
    const int OP_SUCCESS_TYPE = 4;
    const int OP_ERROR_TYPE = 5;
    unordered_map<string, string> codedBlockMapping;

    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);
    int listenPort = stoi(argv[1]); // first argument is the port ID

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt))) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(listenPort);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 3) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }

    string logFilePath = "./storage-" + to_string(listenPort) + ".log";
    fstream logFile;
    logFile.open(logFilePath, ios::out | ios::app);
    if (!logFile.is_open()) {
        cerr << "Can not open logging file " << logFilePath << endl;
        return -1;
    }
    logFile << "[INFO] Storage backend startup at port: " << listenPort << endl;
    while (true) {
        if ((new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen)) < 0) {
            perror("accept");
            exit(EXIT_FAILURE);
        } else {
            logFile << "[INFO] Accept new connection from client" << endl;
            break;
        }
    }
    char* buffer = new char[MAX_BUFFER_SIZE];
    memset(buffer, 0, MAX_BUFFER_SIZE);
    while (true) {
        int opType;
        int readFromSocketSize = read(new_socket, buffer, MAX_BUFFER_SIZE);
        if (readFromSocketSize <= 0) {
            continue;
        } else {
            logFile << "[INFO] Recv operation from client, request size = " << readFromSocketSize << endl;
            char opTypeBuffer[sizeof(int)];
            memcpy(opTypeBuffer, buffer, sizeof(int));
            int opType = *(int*)opTypeBuffer;
            if (opType > OP_ERROR_TYPE) {
                logFile << "[ERROR] Invalid operation type " << opType << endl;
                continue;
            }
            switch (opType) {
            case OP_READ_TYPE: {
                logFile << "[INFO] Recv read operation, read socket size = " << readFromSocketSize << endl;
                // std::string hexString;
                // for (int i = 0; i < readFromSocketSize; i++) {
                //     appendHex(hexString, buffer[i]);
                // }
                // logFile << "Request buffer = " << hexString << endl;
                long offset, dataSize;
                memcpy(&offset, buffer + sizeof(int), sizeof(long));
                memcpy(&dataSize, buffer + sizeof(int) + sizeof(long), sizeof(long));
                int pathLen = 0;
                memcpy(&pathLen, buffer + 2 * sizeof(long) + sizeof(int), sizeof(int));
                logFile << "[INFO] Read data block path len = " << pathLen << endl;
                char pathBuffer[pathLen];
                memcpy(pathBuffer, buffer + 2 * sizeof(int) + 2 * sizeof(long), pathLen);
                string pathStr = string(pathBuffer, pathLen);
                removeChar(pathStr, '/');

                logFile << "[INFO] Read data block " << pathStr << ", offset = " << offset << ", target size = " << dataSize << endl;
                // read data from file
                string dataFilePath = "./data/" + pathStr + "_" + to_string(offset);
                fstream dataFile;
                dataFile.open(dataFilePath, ios::in | ios::binary);
                if (!dataFile.is_open()) {
                    logFile << "[ERROR] Read data block for " << pathStr << ", can not open data file" << endl;
                    // send error flag
                    memset(buffer, 0, MAX_BUFFER_SIZE);
                    memcpy(buffer, &OP_ERROR_TYPE, sizeof(int));
                    if (!write(new_socket, buffer, 2 * sizeof(int))) {
                        logFile << "[ERROR] Read data block for " << pathStr << ", send error flag error" << endl;
                    } else {
                        logFile << "[INFO] Read data block for " << pathStr << ", send error flag done" << endl;
                    }
                } else {
                    dataFile.seekg(0, ios::end);
                    int len = dataFile.tellg();
                    dataFile.seekg(0, ios::beg);
                    char data[len];
                    dataFile.read(data, len);
                    dataFile.close();
                    // send success flag
                    memset(buffer, 0, MAX_BUFFER_SIZE);
                    memcpy(buffer, &OP_SUCCESS_TYPE, sizeof(int));
                    memcpy(buffer + sizeof(int), &len, sizeof(int));
                    logFile << "[INFO] Read data block for " << pathStr << ", send success flag and content, block size = " << len << endl;
                    // std::string hexString2;
                    // for (int i = 0; i < 2 * sizeof(int); i++) {
                    //     appendHex(hexString2, buffer[i]);
                    // }
                    // logFile << "Response buffer = " << hexString2 << endl;
                    if (!write(new_socket, buffer, 2 * sizeof(int))) {
                        logFile << "[ERROR] Read data block for " << pathStr << ", send success flag error" << endl;
                    } else {
                        logFile << "[INFO] Read data block for " << pathStr << ", send success flag done" << endl;
                    }
                    memset(buffer, 0, MAX_BUFFER_SIZE);
                    memcpy(buffer, data, len);
                    // std::string hexString3;
                    // for (int i = 0; i < len; i++) {
                    //     appendHex(hexString3, buffer[i]);
                    // }
                    // logFile << "Response data buffer = " << hexString3 << endl;
                    if (!write(new_socket, buffer, len)) {
                        logFile << "[ERROR] Read data block for " << pathStr << ", send data error, size = " << len << endl;
                    } else {
                        logFile << "[INFO] Read data block for " << pathStr << ", send data done, size = " << len << endl;
                    }
                }
                break;
            }
            case OP_WRITE_TYPE: {
                logFile << "[INFO] Recv write operation" << endl;
                int pathLen;
                memcpy(&pathLen, buffer + sizeof(int), sizeof(int));
                char pathBuffer[pathLen];
                memcpy(pathBuffer, buffer + 2 * sizeof(int), pathLen);
                string pathStr = string(pathBuffer, pathLen);
                removeChar(pathStr, '/');
                long offset, dataSize;
                memcpy(&offset, buffer + 2 * sizeof(int) + pathLen, sizeof(long));
                memcpy(&dataSize, buffer + 2 * sizeof(int) + pathLen + sizeof(long), sizeof(long));
                // write data to file
                string dataFilePath = "./data/" + pathStr + "_" + to_string(offset);
                logFile << "[INFO] create new file at: " << dataFilePath << ", target write at offset: " << offset << ", data size: " << dataSize << endl;
                fstream dataFile;
                dataFile.open(dataFilePath, ios::out | ios::binary);
                if (!dataFile.is_open()) {
                    logFile << "[ERROR] Write data block for " << pathStr << ", can not open data file" << endl;
                    // send error flag
                    if (!write(new_socket, (char*)&OP_ERROR_TYPE, sizeof(int))) {
                        logFile << "[ERROR] Write data block for " << pathStr << ", send error flag, can not open file" << endl;
                    }
                } else {
                    dataFile.write(buffer + 2 * sizeof(int) + pathLen + 2 * sizeof(long), dataSize);
                    dataFile.close();
                    // send success flag
                    if (!write(new_socket, (char*)&OP_SUCCESS_TYPE, sizeof(int))) {
                        logFile << "[ERROR] Write data block for " << pathStr << ", send success flag error" << endl;
                    } else {
                        logFile << "[INFO] Write data block for " << pathStr << ", send success flag" << endl;
                    }
                }
                break;
            }
            default:
                logFile << "[ERROR] Invalid operation type " << opType << endl;
                continue;
            }
        }
    }
    close(new_socket);
    logFile.close();
    delete[] buffer;
    return 0;
}
