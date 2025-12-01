#include <iostream>
#include <string>
#include "server.h"
#include "client.h"
#include "common.h"
#include <thread>
int main() {
    std::cout << "========================================\n";
    std::cout << "    TCP 文件传输工具 (Windows 版)\n";
    std::cout << "========================================\n";
    std::cout << "请选择运行模式：\n";
    std::cout << "1. 服务端（接收文件）\n";
    std::cout << "2. 客户端（发送文件）\n";
    std::cout << "请输入数字 (1 或 2): ";

    int choice;
    std::cin >> choice;
    std::cout << "请选择分片大小（KB），客户端和服务端需要大小一致：\n";
	size_t sizeKB;
	//std::cin >> sizeKB;
	//modifyBufferSize(sizeKB);
  

    if (choice == 1) {
        std::cin >> sizeKB;
        modifyBufferSize(sizeKB);
        // 全局初始化 Winsock
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "WSAStartup failed.\n";
            return 1;
        }
        const unsigned short PORT = 8888;
        std::string savePath;
        std::cout << "请输入保存文件夹的根目录（默认 D:/test）: ";
        std::cin.ignore();
        std::getline(std::cin, savePath);
        if (savePath.empty()) savePath = "D:/test";

        // 创建监听 socket（由 main 统一管理）
        SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listenSock == INVALID_SOCKET) {
            std::cerr << "socket() failed.\n";
            WSACleanup();
            return 1;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(PORT);
        addr.sin_addr.s_addr = INADDR_ANY;

        if (bind(listenSock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR ||
            listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
            std::cerr << "bind() or listen() failed.\n";
            closesocket(listenSock);
            WSACleanup();
            return 1;
        }

        std::cout << "[*] 多线程服务端启动，监听端口 " << PORT << "，保存路径: " << savePath << "\n";

        while (true) {
            SOCKET client = accept(listenSock, nullptr, nullptr);
            if (client == INVALID_SOCKET) {
                std::cerr << "accept() failed.\n";
                break;
            }

            std::cout << "[+] 新客户端连接，启动处理线程...\n";
            // 启动线程处理该客户端，传入 client socket 和保存路径
            std::thread(handleClient, client, savePath).detach();
        }

        closesocket(listenSock);
        // 清理 Winsock（全局一次）
        WSACleanup();
        return 0;
    }

    //if (choice == 1) {
    //    // 启动服务端
    //    std::cout << "\n【服务端模式】\n";
    //    TcpServer server(); // 监听 8888 端口
    //    if (server.start()) {
    //        std::string savePath;
    //        //std::cout << "请输入要保存的文件路径（例如：D:/test）: ";
    //        //std::cin.ignore(); // 清除换行符
    //        //std::getline(std::cin, savePath); // 支持带空格的路径
    //        if (server.verifyHeartbeat())
    //        {
    //            std::cout << "请输入要保存的文件路径（例如：D:/test）: ";
    //            std::cin.ignore(); // 清除换行符
    //            std::getline(std::cin, savePath); // 支持带空格的路径
    //            if (savePath.empty())
    //                //server.receiveFile();
    //                server.receiveFolder();
    //            else
    //                // server.receiveFile(savePath);
    //                server.receiveFolder(savePath);
    //        }
    //    }
    //}
    else if (choice == 2) {
        std::cin >> sizeKB;
        modifyBufferSize(sizeKB);
        // 启动客户端
        std::cout << "\n【客户端模式】\n";
        
        std::string ip;
        std::vector<std::string> netVec;
		std::string subnet; 
		unsigned short port = 8888; 
       
        std::cout << "请输入子网 IP 前三段（例如：172.25.120）: ";
        std::cin >> subnet;
       
        netVec=scanLocalNetwork( subnet, port);

		ip = selectServer(netVec);
        if (ip.empty()) {
            std::cerr << "未选择有效服务器，程序退出。\n";
            return 1;
		}
        //ip = "127.0.0.1";
        TcpClient client(ip, 8888); // 连接 8888 端口
		while (1) {//断线重新连接服务器
            if (client.connectToServer()) {
                client.sendHeartbeat();
                while (1)
                {
                    std::string filePath;
                    std::cout << "请输入要发送的文件完整路径（例如：C:\\test.zip）: ";
                    while (checkRootPath(filePath) == false) {
                        // std::cin.ignore();

                        std::getline(std::cin, filePath);
                    }
                    // client.sendFile(filePath);
                    client.sendFolder(filePath);
                    if (!client.isConnected())//准备重连
                        break;
                }
            }
           
        }
    }
    else {
        std::cerr << "无效选择！请输入 1 或 2。\n";
    }

    std::cout << "\n按回车键退出...";
    std::cin.get();
    return 0;
}