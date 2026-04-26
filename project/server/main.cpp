//
// Created by 王有鹏 on 2026/4/22.
// 多客户端版本 - 支持优雅退出
//
#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <vector>
#include <algorithm>
#include <mutex>
#include <atomic>
#include <csignal>
#include <map>
#include <cerrno>
/*
 * 服务端接收的标准消息格式
 * NICK:zhangsan\nhelloworld\n
 */

std::vector<int> clientSockets;  // 存储所有客户端的 socket
std::mutex clientsMutex;         // 保护 clientSockets 的互斥锁
std::atomic<bool> running{true}; // 服务器运行标志，多线程安全
int listenFd = -1;               // 监听 socket 单独保存，退出时主动关闭它来打断 accept
// 服务端：存储映射
std::map<int, std::string> clientNames;  // fd → 用户名

// 信号处理函数
void signalHandler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        std::cout << "\n收到退出信号，正在优雅关闭服务器...\n";
        running = false;
        // 主动关闭监听 socket，让阻塞中的 accept 立刻返回
        if (listenFd != -1) {
            close(listenFd);
            listenFd = -1;
        }
    }
}

// 广播消息给所有客户端
void broadcastMessage(const std::string& message, int senderFd) {
    std::lock_guard<std::mutex> lock(clientsMutex);
    for (int clientFd : clientSockets) {
        if (clientFd != senderFd) {
            send(clientFd, message.c_str(), message.size(), 0);
        }
    }
}

// 处理单个客户端的函数
void handleClient(int clientFd, int clientId) {
    std::string buffer;
    char temp[1024];

    // 发送欢迎消息
    // 发送欢迎消息（不再自动分配昵称，等客户端主动设置）
    std::string welcome = "Welcome! Please set your nickname by sending: NICK:yourname\n";
    send(clientFd, welcome.c_str(), welcome.size(), 0);

    // 设置 socket 接收超时，让 recv 不再无限阻塞
    struct timeval tv;
    tv.tv_sec = 0;
    tv.tv_usec = 100000;  // 100ms 超时
    setsockopt(clientFd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    //为recv开启了一个计时器，超时就不再等待，防止线程卡在recv接收阶段
    //而无法检查running状态，及时响应退出命令

    while (running) {
        int bytes = recv(clientFd, temp, sizeof(temp) - 1, 0);
        //让recv最多读取1023个字节，留下一位\0的位置，符合c语言风格

        if (bytes < 0) {
            // 超时或错误，检查是否需要退出
            if (!running) {
                break;
            }
            continue;
        }

        if (bytes == 0) {
            // 客户端主动断开
            std::cout << "Client #" << clientId << " disconnected\n";
            broadcastMessage("Client #" + std::to_string(clientId) + " left the chat\n", clientFd);
            break;
        }

        temp[bytes] = '\0';
        buffer += temp;

        // 按 \n 拆分消息
        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            //npos是没有这个位置的意思，就是找不到'\n'的位置
            std::string message = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);//删除已经处理的数据
            //上方的范围都是开区间！
            if (message.substr(0, 5) == "NICK:") {
                std::string name = message.substr(5);
                if (!name.empty()) {
                    {
                        // 这里只更新共享昵称表，先释放锁再广播，避免和 broadcastMessage 重复加锁导致卡住
                        // 更新昵称时需要保护共享 map
                        std::lock_guard<std::mutex> lock(clientsMutex);
                        clientNames[clientFd] = name;
                    }
                    // 广播新用户加入
                    broadcastMessage(name + " joined the chat\n", clientFd);
                    std::cout << "Client #" << clientId << " set nickname: " << name << "\n";
                    send(clientFd, ("Welcome, " + name + "! You have joined the chat.\n").c_str(),
         ("Welcome, " + name + "! You have joined the chat.\n").size(), 0);
                } else {
                    std::string msg = "Invalid nickname. Use: NICK:yourname\n";
                    send(clientFd, msg.c_str(), msg.size(), 0);
                }
            }else {
                // 普通消息：查找昵称
                std::string displayName;
                {
                    // 这里只在读取昵称时持锁，取到结果后立刻释放，后面的广播不能继续占着这把锁
                    // 查找昵称时只在读取共享 map 的阶段持锁
                    std::lock_guard<std::mutex> lock(clientsMutex);
                    auto it = clientNames.find(clientFd);
                    if (it != clientNames.end()) {
                        displayName = it->second;//second代表值和value一样
                    } else {
                        displayName = "Client #" + std::to_string(clientId);
                        //如果这个客户端没设置名字就用默认编号
                    }
                }

                std::cout << displayName << " said: " << message << "\n";
                std::string broadcastMsg = displayName + ": " + message + "\n";
                broadcastMessage(broadcastMsg, clientFd);
            }

        }
    }

    // 从客户端列表中移除
    {
        std::lock_guard<std::mutex> lock(clientsMutex);

        auto it = std::find(clientSockets.begin(), clientSockets.end(), clientFd);
        if (it != clientSockets.end()) {
            clientSockets.erase(it);
        }
        clientNames.erase(clientFd);
        //将name数据也删掉
    }

    close(clientFd);
    std::cout << "Client #" << clientId << " 线程已结束\n";
}

int main() {
    // 注册信号处理
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // 创建套接字
    listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) {
        std::cout << "socket create failed\n";
        return 1;
    }

    // 设置地址重用
    int opt = 1;
    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 设置 accept 超时
    struct timeval tv;
    tv.tv_sec = 1;
    tv.tv_usec = 0;
    setsockopt(listenFd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5555);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listenFd, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cout << "bind failed\n";
        close(listenFd);
        listenFd = -1;
        return 1;
    }

    if (listen(listenFd, 10) < 0) {
        std::cout << "listen failed\n";
        close(listenFd);
        listenFd = -1;
        return 1;
    }

    std::cout << "Server is listening on port 5555...\n";
    std::cout << "Multi-client chat server started.\n";
    std::cout << "Press Ctrl+C to stop the server.\n";

    int nextClientId = 1;
    std::vector<std::thread> clientThreads;

    while (running) {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        int clientFd = accept(listenFd, (sockaddr*)&clientAddr, &clientLen);

        if (clientFd < 0) {
            // 监听 socket 被关闭后，accept 会立刻返回，主循环可以据此结束
            if (!running) {
                break;
            }
            // 被信号打断或超时都不算异常，继续检查下一轮
            if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            std::cout << "accept failed\n";
            continue;
        }

        // 获取客户端 IP 和端口
        char clientIp[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, clientIp, INET_ADDRSTRLEN);
        std::cout << "New connection from " << clientIp << ":" << ntohs(clientAddr.sin_port)
                  << " assigned ID #" << nextClientId << "\n";

        // 添加到客户端列表
        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clientSockets.push_back(clientFd);
        }

        // 创建线程处理这个客户端
        clientThreads.emplace_back(handleClient, clientFd, nextClientId);
        nextClientId++;
    }

    std::cout << "停止接受新连接，等待现有客户端断开...\n";

    // 如果还没在信号处理中关闭，这里再兜底释放一次监听 socket
    if (listenFd != -1) {
        close(listenFd);
        listenFd = -1;
    }

    // 等待所有客户端线程结束
    for (auto& t : clientThreads) {
        if (t.joinable()) {
            t.join();
        }
    }

    std::cout << "所有客户端已断开，服务器安全退出。\n";
    return 0;
}
