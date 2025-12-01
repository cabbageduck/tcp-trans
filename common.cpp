#include "common.h"
#include "client.h"
#include <mutex>
#include "server.h"

bool checkRootPath(const fs::path& rootPath) {
    if (rootPath.empty()) {
        //std::cerr << "错误：根路径为空\n";
        return false;
    }

    std::error_code ec;
    auto status = fs::status(rootPath, ec);

    if (ec) {
        std::cerr << "错误：无法访问路径 - " << rootPath << "，原因：" << ec.message() << "\n";
        return false;
    }

    if (!fs::exists(status)) {
        std::cerr << "错误：路径不存在 - " << rootPath << "\n";
        return false;
    }

    //if (!fs::is_directory(status)) {
    //    std::cerr << "错误：路径不是目录 - " << rootPath << "\n";
    //    return false;
    //}

    return true;
}

bool isDirectory(const fs::path& p) {
    std::error_code ec;
    auto status = fs::status(p, ec);  // 不抛异常，用 error_code

    if (ec) {
        std::cerr << "无法访问路径: " << p << " (" << ec.message() << ")\n";
        return false;  // 或根据需求返回 optional<bool> 等
    }

    return fs::is_directory(status);
}

bool isRegularFile(const fs::path& p) {
    std::error_code ec;
    auto status = fs::status(p, ec);

    if (ec) {
        std::cerr << "无法访问路径: " << p << " (" << ec.message() << ")\n";
        return false;
    }

    return fs::is_regular_file(status);
}


std::vector<std::string> scanLocalNetwork(const std::string& subnet, unsigned short port) {
    std::vector<std::string> validIps;
    std::mutex mtx;

    std::vector<std::thread> threads;
    for (int i = 1; i <= 254; ++i) {
        std::string ip = subnet + "." + std::to_string(i);

        threads.emplace_back([&, ip, port]() {
            TcpClient client(ip,port);
            if (client.connectToServer()) { 
                if (client.sendHeartbeat()) {
                    std::lock_guard<std::mutex> lock(mtx);
                    validIps.push_back(ip);
                    std::cout << "[+] Active server: " << ip << std::endl;
                }
            }
            });
    }

    for (auto& t : threads) {
        if (t.joinable()) t.join();
    }

    return validIps;
}

std::string selectServer(const std::vector<std::string>& servers) {
    if (servers.empty()) {
        std::cout << "[-] No servers responded.\n";
        return "";
    }

    std::cout << "\n--- Available Servers ---\n";
    for (size_t i = 0; i < servers.size(); ++i) {
        std::cout << (i + 1) << ". " << servers[i] << "\n";
    }

    int choice;
    std::cout << "Choose a server (1-" << servers.size() << "): ";
    std::cin >> choice;

    while(choice < 1 || choice >(int)servers.size()) {
        return "请重新选择正确编号";
    }
    return servers[choice - 1];
}



void handleClient(SOCKET clientSocket, const std::string& savePath) 
    { // 启动服务端
        //std::cout << "\n【服务端模式】\n";
        unsigned short port = 8888;
        TcpServer server(clientSocket);
      //  if (server.start()) {
          
            //std::cout << "请输入要保存的文件路径（例如：D:/test）: ";
            //std::cin.ignore(); // 清除换行符
            //std::getline(std::cin, savePath); // 支持带空格的路径
            if (server.verifyHeartbeat())
            {
                //std::cout << "请输入要保存的文件路径（例如：D:/test）: ";
                //std::cin.ignore(); // 清除换行符
                //std::getline(std::cin, savePath); // 支持带空格的路径
                if (savePath.empty())
                    //server.receiveFile();
                    server.receiveFolder();
                else
                    // server.receiveFile(savePath);
                    server.receiveFolder(savePath);
            }
      //  }
        return;
    }


size_t com_bufferSize = BUFFERSIZE;

size_t getBufferSize()
{
    return com_bufferSize;
}

void modifyBufferSize(size_t newSize)
{
	com_bufferSize = newSize*1024;
}