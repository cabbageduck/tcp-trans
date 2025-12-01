#ifndef SERVER
#define SERVER
#include<WinSock2.h>
#include <string>
#include "common.h"
#include <fstream>
#include <vector>
class TcpServer {
public:
    TcpServer(unsigned short port = 8888);

    explicit TcpServer(SOCKET clientSock);

    ~TcpServer();

    bool start();

    //已弃用
    bool receiveFile(const std::string& savePath="D:/test/3.pdf"); // savePath 是保存文件的完整路径

    // ========================
// 接收整个文件夹到指定目录
// ========================
    bool receiveFolder(/*SOCKET_TYPE clientSocket,*/ const std::string& downloadRoot="D:/test");

    bool verifyHeartbeat();

private:
    SOCKET serverSocket;   // 服务器监听 socket（用于 accept 新连接）
    SOCKET clientSocket;   // 与客户端通信的 socket（accept 后得到）
    unsigned short port;   // 服务器监听的端口号
    bool initialized;      // 标记 Winsock 是否已成功初始化
};
#endif