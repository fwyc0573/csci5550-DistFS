/*
 * DistFS - Storage Node Server
 * Handles STORE and FETCH requests for file chunks
 */

#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

#include "dfs_common.h"

using namespace std;

/* Remove specific char from string */
static void strip_char(string &s, char ch)
{
    s.erase(remove(s.begin(), s.end(), ch), s.end());
}

/* Log file stream */
static fstream g_log;

/* Write log message */
static void slog(const string &msg)
{
    g_log << msg << endl;
    g_log.flush();
}

/* Handle FETCH (read) command
 * Reads multiple chunks starting from 'off' and returns up to 'chunk_sz' bytes
 */
static void handle_fetch(int cli_fd, char *buf, int rx_len)
{
    long off, chunk_sz;
    int path_len;

    memcpy(&off, buf + sizeof(int), sizeof(long));
    memcpy(&chunk_sz, buf + sizeof(int) + sizeof(long), sizeof(long));
    memcpy(&path_len, buf + sizeof(int) + 2 * sizeof(long), sizeof(int));

    char path_buf[path_len + 1];
    memcpy(path_buf, buf + 2 * sizeof(int) + 2 * sizeof(long), path_len);
    path_buf[path_len] = '\0';

    string fpath(path_buf);
    strip_char(fpath, '/');

    slog("[FETCH] file=" + fpath + " off=" + to_string(off) + " req_sz=" + to_string(chunk_sz));

    /* Calculate expected chunk offsets directly instead of scanning directory
     * Each chunk file stores NODE_CHUNK_SIZE bytes (64KB with big_writes optimization)
     * Chunk files are named: filename_offset where offset is the original file offset
     * For node i, chunks are at offsets: 0, FUSE_WRITE_SIZE, 2*FUSE_WRITE_SIZE, ...
     *
     * Note: chunk_sz from client is the total requested size (e.g., 128KB)
     * Each node stores chunk_sz/DATA_NODES bytes per offset (e.g., 64KB)
     * We need to find enough chunks to satisfy chunk_sz/DATA_NODES bytes
     */
    const long WRITE_CHUNK = FUSE_WRITE_SIZE; /* 128KB with big_writes enabled */
    const long NODE_CHUNK = NODE_CHUNK_SIZE;  /* 64KB per node per write */

    /* Calculate how many bytes this node should return */
    /* chunk_sz is the total request size, each node stores half */
    long node_req_size = (chunk_sz + DATA_NODES - 1) / DATA_NODES;

    /* Find chunks in range [off, off+node_req_size*DATA_NODES) by direct calculation
     * We need to find chunks that cover the requested range for this node
     */
    vector<pair<long, string>> chunks;
    long start_chunk = (off / WRITE_CHUNK) * WRITE_CHUNK;

    /* Calculate how many FUSE write operations we need to cover */
    long end_off = off + chunk_sz; /* Use original request size for range calculation */
    for (long chunk_off = start_chunk; chunk_off < end_off; chunk_off += WRITE_CHUNK)
    {
        string fname = fpath + "_" + to_string(chunk_off);
        string data_path = "./data/" + fname;

        /* Check if file exists */
        struct stat st;
        if (stat(data_path.c_str(), &st) == 0)
        {
            chunks.push_back({chunk_off, fname});
        }
    }

    if (chunks.empty())
    {
        slog("[FETCH] ERR: no chunks found for " + fpath + " at off=" + to_string(off));
        int resp[2] = {RESP_FAIL, 0};
        ssize_t w = write(cli_fd, resp, 2 * sizeof(int));
        (void)w;
        return;
    }

    /* Sort chunks by offset (should already be sorted) */
    sort(chunks.begin(), chunks.end());

    /* Read and combine all chunks into a contiguous buffer */
    int total_len = 0;
    for (auto &chunk : chunks)
    {
        string data_path = "./data/" + chunk.second;
        struct stat st;
        if (stat(data_path.c_str(), &st) == 0)
        {
            total_len += st.st_size;
        }
    }

    char *combined = new char[total_len]();
    int write_pos = 0;

    for (auto &chunk : chunks)
    {
        string data_path = "./data/" + chunk.second;
        int fd = open(data_path.c_str(), O_RDONLY);
        if (fd < 0)
        {
            slog("[FETCH] WARN: cannot open " + data_path);
            continue;
        }

        struct stat st;
        fstat(fd, &st);
        int flen = st.st_size;

        ssize_t rd = read(fd, combined + write_pos, flen);
        close(fd);
        if (rd > 0)
            write_pos += rd;
    }

    /* Send success + length header */
    int resp[2] = {RESP_OK, write_pos};
    ssize_t w1 = write(cli_fd, resp, 2 * sizeof(int));

    /* Send actual data in chunks to avoid blocking */
    int sent = 0;
    while (sent < write_pos)
    {
        int to_send = write_pos - sent;
        if (to_send > 65536)
            to_send = 65536;
        ssize_t w = write(cli_fd, combined + sent, to_send);
        if (w <= 0)
            break;
        sent += w;
    }
    (void)w1;
    slog("[FETCH] OK: sent " + to_string(write_pos) + " bytes from " + to_string(chunks.size()) + " chunks");

    delete[] combined;
}

/* Handle STORE (write) command */
static void handle_store(int cli_fd, char *buf, int rx_len)
{
    int path_len;
    long off, chunk_sz;

    memcpy(&path_len, buf + sizeof(int), sizeof(int));

    char path_buf[path_len + 1];
    memcpy(path_buf, buf + 2 * sizeof(int), path_len);
    path_buf[path_len] = '\0';

    string fpath(path_buf);
    strip_char(fpath, '/');

    memcpy(&off, buf + 2 * sizeof(int) + path_len, sizeof(long));
    memcpy(&chunk_sz, buf + 2 * sizeof(int) + path_len + sizeof(long), sizeof(long));

    string data_path = "./data/" + fpath + "_" + to_string(off);
    slog("[STORE] file=" + fpath + " off=" + to_string(off) + " sz=" + to_string(chunk_sz));

    fstream data_file(data_path, ios::out | ios::binary);
    if (!data_file.is_open())
    {
        slog("[STORE] ERR: cannot create " + data_path);
        int resp = RESP_FAIL;
        ssize_t w = write(cli_fd, &resp, sizeof(int));
        (void)w;
        return;
    }

    data_file.write(buf + 2 * sizeof(int) + path_len + 2 * sizeof(long), chunk_sz);
    data_file.close();

    int resp = RESP_OK;
    ssize_t w = write(cli_fd, &resp, sizeof(int));
    (void)w;
    slog("[STORE] OK: wrote " + to_string(chunk_sz) + " bytes");
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        cerr << "Usage: " << argv[0] << " <port>" << endl;
        return 1;
    }

    int port = stoi(argv[1]);

    /* Open log file */
    string log_path = "./storage-" + to_string(port) + ".log";
    g_log.open(log_path, ios::out | ios::app);
    if (!g_log.is_open())
    {
        cerr << "Cannot open log: " << log_path << endl;
        return 1;
    }

    slog("[INIT] Storage node starting on port " + to_string(port));

    /* Create socket */
    int srv_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (srv_fd < 0)
    {
        perror("socket");
        return 1;
    }

    int opt = 1;
    setsockopt(srv_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt));

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(srv_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        return 1;
    }

    if (listen(srv_fd, 3) < 0)
    {
        perror("listen");
        return 1;
    }

    slog("[INIT] Listening...");

    char *buf = new char[NET_BUF_CAP];
    socklen_t addr_len = sizeof(addr);

    /* Main server loop - accept connections and handle requests */
    while (true)
    {
        int cli_fd = accept(srv_fd, (struct sockaddr *)&addr, &addr_len);
        if (cli_fd < 0)
        {
            perror("accept");
            continue;
        }

        slog("[CONN] Client connected");

        /* Handle requests from this client */
        while (true)
        {
            /* First read the command header to determine packet size */
            int cmd;
            ssize_t header_rx = read(cli_fd, &cmd, sizeof(int));
            if (header_rx <= 0)
            {
                if (header_rx < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                    continue;
                if (header_rx == 0)
                    slog("[CONN] Client disconnected");
                else
                    slog("[ERR] read error: " + string(strerror(errno)));
                break;
            }

            memset(buf, 0, NET_BUF_CAP);
            memcpy(buf, &cmd, sizeof(int));

            if (cmd == CMD_STORE)
            {
                /* STORE packet format: cmd(4) | path_len(4) | path | off(8) | chunk_sz(8) | data
                 * We need to read the header first to know the total packet size
                 */

                /* Read path_len */
                int path_len;
                ssize_t rx = read(cli_fd, &path_len, sizeof(int));
                if (rx != sizeof(int))
                {
                    slog("[ERR] Failed to read path_len");
                    break;
                }
                memcpy(buf + sizeof(int), &path_len, sizeof(int));

                /* Read path */
                int total_read = 0;
                while (total_read < path_len)
                {
                    rx = read(cli_fd, buf + 2 * sizeof(int) + total_read, path_len - total_read);
                    if (rx <= 0)
                        break;
                    total_read += rx;
                }
                if (total_read != path_len)
                {
                    slog("[ERR] Failed to read path");
                    break;
                }

                /* Read offset and chunk_sz */
                long off, chunk_sz;
                rx = read(cli_fd, &off, sizeof(long));
                if (rx != sizeof(long))
                {
                    slog("[ERR] Failed to read offset");
                    break;
                }
                memcpy(buf + 2 * sizeof(int) + path_len, &off, sizeof(long));

                rx = read(cli_fd, &chunk_sz, sizeof(long));
                if (rx != sizeof(long))
                {
                    slog("[ERR] Failed to read chunk_sz");
                    break;
                }
                memcpy(buf + 2 * sizeof(int) + path_len + sizeof(long), &chunk_sz, sizeof(long));

                /* Read data chunk - may require multiple reads */
                int data_offset = 2 * sizeof(int) + path_len + 2 * sizeof(long);
                total_read = 0;
                while (total_read < chunk_sz)
                {
                    rx = read(cli_fd, buf + data_offset + total_read, chunk_sz - total_read);
                    if (rx <= 0)
                        break;
                    total_read += rx;
                }
                if (total_read != chunk_sz)
                {
                    slog("[ERR] Incomplete data read: " + to_string(total_read) + "/" + to_string(chunk_sz));
                    break;
                }

                handle_store(cli_fd, buf, data_offset + chunk_sz);
            }
            else if (cmd == CMD_FETCH)
            {
                /* FETCH packet format: cmd(4) | off(8) | req_sz(8) | path_len(4) | path
                 * Total header size is fixed once we know path_len
                 */
                int remaining = sizeof(long) * 2 + sizeof(int); /* off + req_sz + path_len */
                int total_read = 0;
                while (total_read < remaining)
                {
                    ssize_t rx = read(cli_fd, buf + sizeof(int) + total_read, remaining - total_read);
                    if (rx <= 0)
                        break;
                    total_read += rx;
                }
                if (total_read != remaining)
                {
                    slog("[ERR] Failed to read FETCH header");
                    break;
                }

                int path_len;
                memcpy(&path_len, buf + sizeof(int) + 2 * sizeof(long), sizeof(int));

                /* Read path */
                total_read = 0;
                while (total_read < path_len)
                {
                    ssize_t rx = read(cli_fd, buf + 2 * sizeof(int) + 2 * sizeof(long) + total_read, path_len - total_read);
                    if (rx <= 0)
                        break;
                    total_read += rx;
                }
                if (total_read != path_len)
                {
                    slog("[ERR] Failed to read path");
                    break;
                }

                handle_fetch(cli_fd, buf, 2 * sizeof(int) + 2 * sizeof(long) + path_len);
            }
            else
            {
                slog("[ERR] Unknown cmd: " + to_string(cmd));
            }
        }

        close(cli_fd);
        slog("[CONN] Connection closed, waiting for new client...");
    }

    delete[] buf;
    close(srv_fd);
    g_log.close();

    return 0;
}
