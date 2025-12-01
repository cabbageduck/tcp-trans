#include "server.h"
#include <iostream>  
#include <fstream>    // 用于文件读写（std::ofstream）
#include <vector>   
#include<algorithm>

#pragma comment(lib, "ws2_32.lib")
//
//TcpServer::TcpServer(unsigned short port)
//    : port(port), serverSocket(INVALID_SOCKET), clientSocket(INVALID_SOCKET), initialized(false) {
//
//    // Windows 网络程序必须先调用 WSAStartup，否则 socket 等函数会失败
//    WSADATA wsaData; // 用于接收 Winsock 的版本信息
//    int result = WSAStartup(MAKEWORD(2, 2), &wsaData); // 请求使用 Winsock 2.2 版本
//    if (result != 0) {
//        // 如果返回值不是 0，说明初始化失败
//        std::cerr << "错误：WSAStartup 初始化失败！错误代码: " << result << std::endl;
//        return; // 不设置 initialized = true
//    }
//    initialized = true; // 标记 Winsock 已成功初始化
//}

// 移除全局 WSAStartup/WSACleanup，改由 main 负责
TcpServer::TcpServer(unsigned short port)
    : port(port), serverSocket(INVALID_SOCKET), clientSocket(INVALID_SOCKET), initialized(false) {
    // Winsock 初始化在 main 开头统一做一次
    initialized = true;
}

// 用于多线程处理已连接的客户端
TcpServer::TcpServer(SOCKET clientSock)
    : serverSocket(INVALID_SOCKET), clientSocket(clientSock), port(0), initialized(false) {
}

TcpServer::~TcpServer() {
    if (clientSocket != INVALID_SOCKET) {
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
    }
    if (serverSocket != INVALID_SOCKET) {
        closesocket(serverSocket);
        serverSocket = INVALID_SOCKET;
    }
}

//// 析构函数：清理资源
//TcpServer::~TcpServer() {
//    // 先关闭客户端连接 socket
//    if (clientSocket != INVALID_SOCKET) {
//        closesocket(clientSocket); // 关闭与客户端的通信 socket
//        clientSocket = INVALID_SOCKET;
//    }
//    // 再关闭服务器监听 socket
//    if (serverSocket != INVALID_SOCKET) {
//        closesocket(serverSocket); // 关闭监听 socket
//        serverSocket = INVALID_SOCKET;
//    }
//    // 最后清理 Winsock 环境
//    if (initialized) {
//        WSACleanup(); // 释放 Winsock 资源，必须与 WSAStartup 成对使用
//    }
//}

// 启动服务器：创建监听 socket 并等待客户端连接
bool TcpServer::start() {
    // 创建 TCP socket
    // AF_INET 表示使用 IPv4
    // SOCK_STREAM 表示使用 TCP（流式协议）
    // IPPROTO_TCP 明确指定 TCP 协议
    serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        std::cerr << "错误：创建 socket 失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }

    // 配置服务器地址结构体
    sockaddr_in serverAddr = { 0 }; // 初始化为 0
    serverAddr.sin_family = AF_INET;           // 地址族：IPv4
    serverAddr.sin_addr.s_addr = INADDR_ANY;   // 监听所有网卡（0.0.0.0）
    serverAddr.sin_port = htons(port);         // 将端口号转为网络字节序（大端）

    // 绑定 socket 到指定 IP 和端口
    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "错误：bind() 失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }

    // 开始监听连接请求，最多排队 1000 个连接
    if (listen(serverSocket, 1000) == SOCKET_ERROR) {
        std::cerr << "错误：listen() 失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }

    std::cout << "服务器启动成功！正在监听端口 " << port << "...\n";

    // 阻塞等待客户端连接（accept 会一直等待，直到有客户端连上来）
    clientSocket = accept(serverSocket, nullptr, nullptr);
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "错误：accept() 失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }

    std::cout << "客户端已连接！\n";
    return true;
}

// ===== 新增：心跳验证阶段 =====
bool TcpServer::verifyHeartbeat() {
    char buffer[256] = { 0 };
    int bytesRecv = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
    if (bytesRecv > 0) {
        buffer[bytesRecv] = '\0'; // 确保字符串结尾

        if (std::string(buffer) == "PING") {
            // 是心跳包，回复 PONG
            send(clientSocket, "PONG", 4, 0);
            std::cout << "收到心跳，已回复 PONG\n";
        }
        else {
            // 不是心跳包，可能是直接发文件？根据你的协议决定
            // 为安全起见，可关闭连接
            std::cout << "非法请求，关闭连接\n";
            closesocket(clientSocket);
            return false;
        }
    }
    else {
        closesocket(clientSocket);
        return false;
    }
}

// 接收文件：从 clientSocket 接收文件数据并保存//已弃用
bool TcpServer::receiveFile(const std::string& savePath) {
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "错误：没有客户端连接！\n";
        return false;
    }

    // 接收文件大小（8 字节，uint64_t 类型）
    uint64_t fileSizeNet = 0;
    int bytesReceived = recv(clientSocket, (char*)&fileSizeNet, sizeof(fileSizeNet), 0);
    if (bytesReceived != sizeof(fileSizeNet)) {
        std::cerr << "错误：未能完整接收文件大小！\n";
        return false;
    }

    // 将网络字节序（大端）转为主机字节序（Windows 是小端，需转换）
	// 发送端用 htonll 发送,所以要用ntohll转化主机字节序

    uint64_t fileSize = ntohll(fileSizeNet);
    std::cout << "准备接收文件，大小: " << fileSize << " 字节\n";

    // 打开文件用于写入（二进制模式）
    std::ofstream outFile(savePath, std::ios::binary);
    if (!outFile.is_open()) {
        std::cerr << "错误：无法创建或打开文件: " << savePath << "\n";
        return false;
    }

    // 循环接收文件数据（分块接收，避免内存溢出）
    const size_t BUFFER_SIZE = 64 * 1024; // 每次接收 64KB
    std::vector<char> buffer(BUFFER_SIZE); // 动态缓冲区
    uint64_t totalReceived = 0;            // 已接收字节数

    while (totalReceived < fileSize) {
        // 计算本次应接收的字节数（避免最后一块超限）
        size_t toReceive = (fileSize - totalReceived > BUFFER_SIZE) ?
            BUFFER_SIZE : static_cast<size_t>(fileSize - totalReceived);

        // 调用 recv 接收数据
        int received = recv(clientSocket, buffer.data(), static_cast<int>(toReceive), 0);
        if (received <= 0) {
            // received == 0 表示对方关闭连接，<0 表示出错
            std::cerr << "错误：连接中断或接收失败！\n";
            outFile.close();
            return false;
        }

        // 将接收到的数据写入文件
        outFile.write(buffer.data(), received);
        totalReceived += received;

        // 实时显示进度（覆盖同一行）
        std::cout << "\r进度: " << (totalReceived * 100 / fileSize)
            << "% (" << totalReceived << " / " << fileSize << " 字节)";
        std::cout.flush(); // 立即刷新输出
    }

    outFile.close(); // 关闭文件
    std::cout << "\n文件接收完成！已保存为: " << savePath << std::endl;
    return true;
}




bool TcpServer::receiveFolder(/*SOCKET_TYPE clientSocket, */const std::string& downloadRoot) {
    fs::path rootPath(downloadRoot);
    //if (!fs::exists(rootPath)) {
    //    fs::create_directories(rootPath);
    //    std::cout << "已创建下载目录: " << downloadRoot << "\n";
    //}
    try {
        if (!fs::exists(rootPath)) {
            fs::create_directories(rootPath);
            std::cout << "已创建下载目录: " << rootPath << "\n";
        }
    }
    catch (const fs::filesystem_error& ex) {
        std::cerr << " 文件系统错误: 无法访问或创建目录 '"
            << rootPath << "'\n"
            << "原因: " << ex.what() << "\n";
        return false; 
    }

    std::cout << "开始接收内容到: " << downloadRoot << "\n";

    while (true) {
        uint8_t type;
        if (!recvAll(clientSocket, &type, sizeof(type))) {
            //std::cerr << "接收条目类型失败。\n";
            return false;
        }

        if (type == ENTRY_END) {
            std::cout << "收到传输结束标志。\n";
            break;
        }

        std::string relPathStr = recvString(clientSocket);
        if (relPathStr.empty()) {
            std::cerr << "接收路径失败。\n";
            return false;
        }

        fs::path fullPath = rootPath / relPathStr;
        fullPath=fullPath.generic_string();

        if (type == ENTRY_DIRECTORY) {
            fs::create_directories(fullPath);
            std::cout << "已创建目录: " << fullPath << "\n";

        }
        else if (type == ENTRY_FILE) {
            uint64_t fileSizeNet;
            ////////////////////////////////
            uint64_t existingSize = 0;
            if (fs::exists(fullPath) && !fs::is_directory(fullPath)) 
            {
				existingSize = fs::file_size(fullPath);//获取已存在的文件大小
            }
			// 发送已经存在的文件大小给客户端，作为续传的起始点
            uint64_t offsetNet = htonll(existingSize);
            if (!sendAll(clientSocket, &offsetNet, sizeof(offsetNet))) {
                std::cerr << "发送续传偏移量失败。\n";
                return false;
            }
			///////////////////////////////


            if (!recvAll(clientSocket, &fileSizeNet, sizeof(fileSizeNet))) {
                std::cerr << "接收文件大小失败。\n";
                return false;
            }
            uint64_t fileSize = ntohll(fileSizeNet);
          
            // 确保父目录存在
            fs::create_directories(fullPath.parent_path());

            ////**********************************
            // // 断点续传
            //uint64_t existingSize = 0;
            //if (fs::exists(fullPath) && !fs::is_directory(fullPath)) {
            //    existingSize = fs::file_size(fullPath);
            //    if (existingSize > fileSize) {
            //        std::cout << "警告：本地文件比远端大，可能不一致。将覆盖。\n";
            //        fs::remove(fullPath);
            //        existingSize = 0;
            //    }
            //}
            /////////////////////

            ////// 发送“请从 existingSize 开始发送”
            ////uint64_t offsetNet = htonll(existingSize);
            ////if (!sendAll(clientSocket, &offsetNet, sizeof(offsetNet))) {
            ////    std::cerr << "发送续传偏移量失败。\n";
            ////    return false;
            ////}

            // 如果文件已完整接收
            if (existingSize >= fileSize) {
                std::cout << "文件已完整接收，跳过: " << fullPath << "\n";
                continue; // 跳过接收数据
            }

            // 以追加模式打开文件
            std::ofstream outFile(fullPath, std::ios::binary | std::ios::app);
            if (!outFile) {
                std::cerr << "无法打开文件用于续传: " << fullPath << "\n";
                return false;
            }

            //**********************************

      /*      std::ofstream outFile(fullPath, std::ios::binary);
            if (!outFile) {
                std::cerr << "无法创建文件: " << fullPath << "\n";
                return false;
            }*/

            //const uint64_t BUFFER_SIZE = 4*1024*1024;
            const uint64_t BUFFER_SIZE = getBufferSize();

            std::vector<char> buffer(BUFFER_SIZE);
            uint64_t total = existingSize;;
            while (total < fileSize) {
                uint64_t toRead = std::min(BUFFER_SIZE, fileSize - total);
                if (!recvAll(clientSocket, buffer.data(), toRead)) {
                    outFile.close();
                    return false;
                }
                outFile.write(buffer.data(), static_cast<std::streamsize>(toRead));
                total += toRead;
				double progress = static_cast<double>(total) / static_cast<double>(fileSize) * 100.0;//计算进度百分比
                std::cout << "\r进度: "
                    << static_cast<int>(progress) << "% ("
                    << total << " / " << fileSize << " 字节)";
				std::cout.flush(); // 确保立即输出（避免缓冲延迟）
            }
            outFile.close();
            std::cout << "已接收文件: " << fullPath << " (" << fileSize << " 字节)\n";

        }
        else {
            std::cerr << "未知条目类型: " << static_cast<int>(type) << "\n";
            return false;
        }
    }
    return true;
}