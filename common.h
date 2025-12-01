#ifndef COMMON
#define COMMON

#include <iostream>
#include <string>
#include <cstdint>
#include <filesystem>

namespace fs = std::filesystem;

#define BUFFERSIZE 1024*64

// ========================
// 跨平台 Socket 类型定义
// ========================
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SOCKET_TYPE = SOCKET;
#define CLOSE_SOCKET closesocket
#define INIT_SOCKETS do { \
        WSADATA wsaData; \
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) { \
            std::cerr << "WSAStartup failed.\n"; \
            exit(1); \
        } \
    } while(0)
#define CLEANUP_SOCKETS WSACleanup()
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
using SOCKET_TYPE = int;
#define CLOSE_SOCKET close
#define INIT_SOCKETS ((void)0)
#define CLEANUP_SOCKETS ((void)0)
#endif

// ========================
// 协议：条目类型
// ========================
enum EntryType : uint8_t {
    ENTRY_DIRECTORY = 1,  // 目录条目（包括空目录）
    ENTRY_FILE = 2,  // 文件条目
    ENTRY_END = 3   // 传输结束标志
};


// ========================
// 可靠发送/接收函数（防止 TCP 分包）
// ========================
inline bool sendAll(SOCKET_TYPE sock, const void* buf, size_t len) {
    const char* p = static_cast<const char*>(buf);
    while (len > 0) {
        int sent = send(sock, p, static_cast<int>(len), 0);
        if (sent <= 0) return false;
        p += sent;
        len -= sent;
    }
    return true;
}

inline bool recvAll(SOCKET_TYPE sock, void* buf, size_t len) {
    char* p = static_cast<char*>(buf);
    while (len > 0) {
        int received = recv(sock, p, static_cast<int>(len), 0);
        if (received <= 0) return false;
        p += received;
        len -= received;
    }
    return true;
}

// ========================
// 发送/接收字符串（带长度前缀）
// ========================
inline bool sendString(SOCKET_TYPE sock, const std::string& str) {
    uint64_t len = htonll(static_cast<uint64_t>(str.size()));
    return sendAll(sock, &len, sizeof(len)) &&
        (str.empty() || sendAll(sock, str.data(), str.size()));
}

inline std::string recvString(SOCKET_TYPE sock) {
    uint64_t lenNet;
    if (!recvAll(sock, &lenNet, sizeof(lenNet))) return "";
    uint64_t len = ntohll(lenNet);
    if (len > 1024 * 1024) return ""; // 防止过大
    std::string s(len, '\0');
    if (len > 0 && !recvAll(sock, &s[0], len)) s.clear();
    return s;
}


bool checkRootPath(const fs::path& rootPath);

bool isRegularFile(const fs::path& p);

bool isDirectory(const fs::path& p);

//subnet 示例："192.168.1" 没有最后8位
std::vector<std::string> scanLocalNetwork(const std::string& subnet, unsigned short port);

std::string selectServer(const std::vector<std::string>& servers);

void handleClient(SOCKET clientSocket, const std::string& savePath);

size_t getBufferSize();
void modifyBufferSize(size_t newSize);

#endif // !COMMON