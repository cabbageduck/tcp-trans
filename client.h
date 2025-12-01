#ifndef CLIENT
#define CLIENT
#include<WinSock2.h>
#include "common.h"
#include <fstream>
#include <vector>
#include <string>

class TcpClient {
public:
    TcpClient(const std::string& serverIp, unsigned short port = 8888);

    ~TcpClient();

    bool connectToServer();

    bool isConnected();

    //发送心跳包
    bool sendHeartbeat();

    //已弃用
    bool sendFile(const std::string& filePath); // filePath 是要发送的文件路径,要指定文件名

 // ========================
// 发送单个文件的内容（分块）
// ========================
    bool sendFileContent(/*SOCKET_TYPE sock, */const fs::path& filePath, uint64_t offset);

 // ========================
// 递归发送整个文件夹
// ========================
    bool sendFolder(/*SOCKET_TYPE sock,*/ const fs::path& rootPath);

private:
    SOCKET clientSocket;   // 客户端 socket
    std::string serverIp;  // 服务器 IP 地址
    unsigned short port;   // 服务器端口
    bool initialized;      // Winsock 是否已初始化
    bool isCon;             //是否已经连接
};
#endif