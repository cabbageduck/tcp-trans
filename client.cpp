#include "client.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <ws2tcpip.h> 
#pragma comment(lib, "ws2_32.lib")



// 构造函数
TcpClient::TcpClient(const std::string& serverIp, unsigned short port)
    : serverIp(serverIp), port(port), clientSocket(INVALID_SOCKET), initialized(false) {

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cerr << "错误：WSAStartup 初始化失败！错误代码: " << result << std::endl;
        return;
    }
    initialized = true;
}

// 析构函数
TcpClient::~TcpClient() {
    if (clientSocket != INVALID_SOCKET) {
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
    }
    if (initialized) {
        WSACleanup();
    }
}

// 连接到服务器
bool TcpClient::connectToServer() {
    clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "错误：创建 socket 失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }

    // 配置服务器地址
    sockaddr_in serverAddr = { 0 };
    serverAddr.sin_family = AF_INET;
    //// 将点分十进制 IP 字符串（如 "192.168.1.100"）转为 32 位整数
    //serverAddr.sin_addr.s_addr = inet_addr(serverIp.c_str());
    //if (serverAddr.sin_addr.s_addr == INADDR_NONE) {
    //    std::cerr << "错误：无效的 IP 地址: " << serverIp << std::endl;
    //    return false;
    //}
    // 将点分十进制 IP 字符串（如 "192.168.1.100"）转为 32 位整数（推荐用 inet_pton 替代 inet_addr）
    if (inet_pton(AF_INET, serverIp.c_str(), &serverAddr.sin_addr) != 1) {
        std::cerr << "错误：无效的 IP 地址: " << serverIp << std::endl;
        return false;
    }
    serverAddr.sin_port = htons(port);

    // 发起连接
    if (connect(clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "错误：连接服务器失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }
    isCon = true;
    std::cout << " 成功连接到服务器 " << serverIp << ":" << port << std::endl;
    return true;
}

bool TcpClient::sendHeartbeat() {
    // 检查是否已连接
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "错误：尚未连接到服务器，无法发送心跳包。\n";
        return false;
    }

    // 设置接收超时（例如 2秒）
    DWORD timeoutMs = 2000;
    if (setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeoutMs, sizeof(timeoutMs)) == SOCKET_ERROR) {
        std::cerr << "警告：设置接收超时失败。\n";
    }

    // 1. 发送 "PING"
    const char* pingMsg = "PING";
    if (send(clientSocket, pingMsg, 4, 0) != 4) {
        std::cerr << "错误：发送心跳包失败！错误代码: " << WSAGetLastError() << std::endl;
        return false;
    }

    // 2. 接收响应
    char buffer[256] = { 0 };
    int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);

    if (bytesReceived <= 0) {
        std::cerr << "错误：未收到心跳响应（可能服务器未实现或已断开）。\n";
        return false;
    }

    buffer[bytesReceived] = '\0'; // 确保字符串结尾

    // 3. 检查是否为 "PONG"
    if (std::string(buffer, bytesReceived) == "PONG") {
        std::cout << "收到服务器心跳响应：PONG\n";
        return true;
    }
    else {
        std::cerr << "错误：收到非法心跳响应: \"" << buffer << "\"\n";
        return false;
    }
}




// 发送文件
bool TcpClient::sendFile(const std::string& filePath) {
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "错误：尚未连接到服务器！\n";
        return false;
    }

    // 【第一步】打开文件并获取大小
    std::ifstream inFile(filePath, std::ios::binary | std::ios::ate);
    if (!inFile.is_open()) {
        std::cerr << "错误：无法打开文件: " << filePath << "\n";
        return false;
    }

    // 获取文件大小（将文件指针移到末尾，tellg 返回位置）
    uint64_t fileSize = inFile.tellg();
    inFile.seekg(0, std::ios::beg); // 回到文件开头

    // 【第二步】发送文件大小（8 字节）
      uint64_t networkFileSize = htonll(fileSize); // 转为网络字节序
   // uint64_t networkFileSize = fileSize; // 转为网络字节序

    if (send(clientSocket, (char*)&networkFileSize, sizeof(networkFileSize), 0) != sizeof(networkFileSize)) {
        std::cerr << "错误：发送文件大小失败！\n";
        return false;
    }

    std::cout << " 正在发送文件: " << filePath << " (" << fileSize << " 字节)\n";

    // 【第三步】分块发送文件内容
    //const size_t BUFFER_SIZE = 64 * 1024;
    const size_t BUFFER_SIZE = getBufferSize();
    std::vector<char> buffer(BUFFER_SIZE);
    uint64_t totalSent = 0;

    while (totalSent < fileSize) {
        // 从文件读取一块数据
        inFile.read(buffer.data(), BUFFER_SIZE);
        size_t bytesRead = inFile.gcount(); // 实际读取的字节数

        //// 发送数据
        //if (send(clientSocket, buffer.data(), static_cast<int>(bytesRead), 0) != static_cast<int>(bytesRead)) {
        //    std::cerr << "错误：发送文件数据失败！\n";
        //    return false;
        //}
        // 循环发送，确保所有数据都发出去
        size_t bytesToSend = bytesRead;
        char* ptr = buffer.data();
        while (bytesToSend > 0) {
            int sent = send(clientSocket, ptr, static_cast<int>(bytesToSend), 0);
            if (sent <= 0) {
                std::cerr << "错误：send() 失败！错误代码: " << WSAGetLastError() << std::endl;
                return false;
            }
            ptr += sent;
            bytesToSend -= sent;
        }

        totalSent += bytesRead;
        std::cout << "\r进度: " << (totalSent * 100 / fileSize)
            << "% (" << totalSent << " / " << fileSize << " 字节)";
        std::cout.flush();
    }

    inFile.close();
    std::cout << "\n文件发送成功！\n";
    return true;
}


//bool TcpClient::sendFileContent(/*SOCKET_TYPE sock,*/ const fs::path& filePath) {
//    std::ifstream file(filePath, std::ios::binary);
//    if (!file) return false;
//
//    const size_t BUFFER_SIZE = 4096;
//    std::vector<char> buffer(BUFFER_SIZE);
//    while (file.read(buffer.data(), BUFFER_SIZE) || file.gcount() > 0) {
//        if (!sendAll(clientSocket, buffer.data(), static_cast<size_t>(file.gcount()))) {
//            return false;
//        }
//    }
//    return true;
//}

bool TcpClient::sendFileContent(const fs::path& filePath, uint64_t offset)
{
	std::ifstream file(filePath, std::ios::binary);
    if (!file)
    {
		std::cerr << "错误：无法打开文件: " << filePath << "\n";
        return false;
    }
	//获取文件总大小
	file.seekg(0, std::ios::end);//移动到文件末尾
	std::streamoff fileSize = file.tellg();//获取当前位置即文件大小
    file.seekg(0,std::ios::beg);//回到文件开头

    if (fileSize <= 0)
    {
        if (fileSize == -1)
        {
            std::cerr << "错误：无法获取文件大小。\n";
            return false;
        }
        std::cout<< "文件为空，无需发送。\n";
        return true;
    }

	//const size_t BUFFER_SIZE = 4 * 1024*1024; // 4MB
    const size_t BUFFER_SIZE = getBufferSize(); 

	std::vector<char> buffer(BUFFER_SIZE);
	std::streamoff totalSent = offset;//已发送字节数
	file.seekg(offset, std::ios::beg);//移动到断点位置

    // 循环读取并发送文件内容
    while (file.read(buffer.data(), BUFFER_SIZE) || file.gcount() > 0) {
        std::streamsize bytesRead = file.gcount(); // 本次实际读取的字节数

        // 发送本次读取的数据
        if (!sendAll(clientSocket, buffer.data(), static_cast<size_t>(bytesRead))) {
            std::cerr << "\n错误：发送文件数据失败！\n";
            return false;
        }

        totalSent += bytesRead;

        // 计算并显示进度百分比
        double progress = static_cast<double>(totalSent) / static_cast<double>(fileSize) * 100.0;
        //Sleep(500);
        std::cout << "\r进度: "
            << static_cast<int>(progress) << "% ("
            << totalSent << " / " << fileSize << " 字节)";
        std::cout.flush(); // 确保立即输出（避免缓冲延迟）
    }

    std::cout << "\n 文件发送完成！\n";
    return true;

}

//bool TcpClient::sendFolder(/*SOCKET_TYPE clientSocket, */ const fs::path & rootPath) {
// //   if(isRegularFile(rootPath))
// //   {
// //       fs::path relPath = fs::relative(entry.path(), rootPath);
// //       // 发送文件条目
// //       uint8_t type = ENTRY_FILE;
// //       uint64_t fileSize = fs::file_size(entry.path());
// //       uint64_t fileSizeNet = htonll(fileSize);
//
// //       if (!sendAll(clientSocket, &type, sizeof(type))) return false;
// //       if (!sendString(clientSocket, relPath.generic_string())) return false;
// //       if (!sendAll(clientSocket, &fileSizeNet, sizeof(fileSizeNet))) return false;
// //       if (!sendFileContent(/*clientSocket,*/ entry.path())) return false;
// //       std::cout << "已发送文件: " << relPath << " (" << fileSize << " 字节)\n";
//
// //       return;
//
//	//}
//
//    std::cout << "正在遍历并发送文件夹: " << rootPath << "\n";
//
//    // 使用 recursive_directory_iterator 遍历所有子项（包括空目录）
//    for (const auto& entry : fs::recursive_directory_iterator(rootPath)) {
//        // 计算相对于 rootPath 的路径（如 "docs/empty"）
//        fs::path relPath = fs::relative(entry.path(), rootPath);
//
//        if (entry.is_directory()) {
//            // 发送目录条目
//            uint8_t type = ENTRY_DIRECTORY;
//            if (!sendAll(clientSocket, &type, sizeof(type))) return false;
//            if (!sendString(clientSocket, relPath.generic_string())) return false;
//            std::cout << "已发送目录: " << relPath << "\n";
//
//        }
//        else if (entry.is_regular_file()) {
//            // 发送文件条目
//            uint8_t type = ENTRY_FILE;
//            uint64_t fileSize = fs::file_size(entry.path());
//            uint64_t fileSizeNet = htonll(fileSize);
//
//            if (!sendAll(clientSocket, &type, sizeof(type))) return false;
//            if (!sendString(clientSocket, relPath.generic_string())) return false;
//            if (!sendAll(clientSocket, &fileSizeNet, sizeof(fileSizeNet))) return false;
//            if (!sendFileContent(/*clientSocket,*/ entry.path())) return false;
//            std::cout << "已发送文件: " << relPath << " (" << fileSize << " 字节)\n";
//        }
//    }
//
//    // 发送结束标志
//    uint8_t endMarker = ENTRY_END;
//    if (!sendAll(clientSocket, &endMarker, sizeof(endMarker))) return false;
//    std::cout << "文件夹发送完成！\n";
//    return true;
//}

bool TcpClient::sendFolder(const fs::path& rootPath) {
    // 判断 rootPath 是文件还是目录
    std::error_code ec;
    auto status = fs::status(rootPath, ec);
    if (ec || !fs::exists(status)) {
        std::cerr << "错误：路径不存在或无法访问 - " << rootPath << "\n";
        return false;
    }

    if (fs::is_regular_file(status)) {
        // 单个文件：当作只有一个文件的传输
        std::cout << "正在发送单个文件: " << rootPath.filename() << "\n";

        uint8_t type = ENTRY_FILE;
        uint64_t fileSize = fs::file_size(rootPath, ec);
        if (ec) {
            std::cerr << "无法获取文件大小: " << rootPath << "\n";
            return false;
        }
        uint64_t fileSizeNet = htonll(fileSize);

        std::string relPathStr = rootPath.filename().generic_string();

        if (!sendAll(clientSocket, &type, sizeof(type))) { isCon = false; return false; }
        if (!sendString(clientSocket, relPathStr)) { isCon = false; return false; }

        uint64_t offsetNet;
        if(recvAll(clientSocket, &offsetNet, sizeof(offsetNet))==false)
        {
            std::cerr << "错误：接收断点续传偏移失败！\n";
            isCon = false;
            return false;
		}
		uint64_t offset = ntohll(offsetNet);

        if (!sendAll(clientSocket, &fileSizeNet, sizeof(fileSizeNet))) { isCon = false; return false; }
        if (!sendFileContent(rootPath,offset)) { isCon = false; return false; }

        std::cout << "已发送文件: " << relPathStr << " (" << fileSize << " 字节)\n";
    }
    else if (fs::is_directory(status)) {
        // 获取顶层目录名
		fs::path dirName = rootPath.filename(); // 仅目录名部分
		// 发送顶层目录条目
        uint8_t type = ENTRY_DIRECTORY;
        if (!sendAll(clientSocket, &type, sizeof(type))) return false;
        if (!sendString(clientSocket, dirName.generic_string())) return false;
        std::cout << "已发送顶层目录: " << dirName << "\n";
        // 目录：递归遍历
        std::cout << "正在遍历并发送文件夹: " << rootPath << "\n";
        for (const auto& entry : fs::recursive_directory_iterator(rootPath)) {
          //  fs::path relPath = fs::relative(entry.path(), rootPath);
            fs::path relPath = dirName / fs::relative(entry.path(), rootPath);
            std::error_code iter_ec;
            auto entry_status = entry.status(iter_ec);
            if (iter_ec) {
                std::cerr << "跳过无法访问的条目: " << entry.path() << "\n";
                continue;
            }

            if (fs::is_directory(entry_status)) {
                uint8_t type = ENTRY_DIRECTORY;
                if (!sendAll(clientSocket, &type, sizeof(type))) return false;
                if (!sendString(clientSocket, relPath.generic_string())) return false;
                std::cout << "已发送目录: " << relPath << "\n";
            }
            else if (fs::is_regular_file(entry_status)) {
                uint8_t type = ENTRY_FILE;
                uint64_t fileSize = fs::file_size(entry.path(), iter_ec);
                if (iter_ec) {
                    std::cerr << "跳过无法读取大小的文件: " << entry.path() << "\n";
                    continue;
                }
                uint64_t fileSizeNet = htonll(fileSize);

                if (!sendAll(clientSocket, &type, sizeof(type)))
                {
                    isCon = false;
                    return false;
                }
                if (!sendString(clientSocket, relPath.generic_string())) 
                {
                    isCon = false;
                    return false;
                }
                uint64_t offsetNet;
                if (recvAll(clientSocket, &offsetNet, sizeof(offsetNet)) == false)
                {
                    std::cerr << "错误：接收断点续传偏移失败！\n";
                    isCon = false;
                    return false;
                }
                /////////////////////
                uint64_t offset = ntohll(offsetNet);
                if (!sendAll(clientSocket, &fileSizeNet, sizeof(fileSizeNet))) 
                {
                    isCon = false;
                    return false;
                }        
                ///////////////////////
                if (!sendFileContent(entry.path(),offset))
                {
                    isCon = false;
                    return false;
                }    
                std::cout << "已发送文件: " << relPath << " (" << fileSize << " 字节)\n";
            }
        }
    }
    else {
        std::cerr << "错误：路径既不是文件也不是目录: " << rootPath << "\n";
        return false;
    }


  
        ///////////////////////////////////////
            // 无论文件还是目录，最后都发送结束标志（保持协议一致）
            uint8_t endMarker = ENTRY_END;
            //下面注释后可以让传输不结束，继续循环传输
           // if (!sendAll(clientSocket, &endMarker, sizeof(endMarker))) return false;
            std::cout << "本次传输完成！\n";
            return true;
    
}

bool TcpClient::isConnected()
{
    return isCon;
}