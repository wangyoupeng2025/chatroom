//
// Created by 王有鹏 on 2026/4/22.
//
#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>

// 接收线程的函数
//client是双向的，能收能发
void receiveMessages(int clientFd) {
    std::string buffer;  // 持久化缓冲区
    char temp[1024];

    while (true) {
        int bytes = recv(clientFd, temp, sizeof(temp) - 1, 0);
        if (bytes <= 0) {
            std::cout << "Disconnected from server\n";
            break;
        }

        temp[bytes] = '\0';
        buffer += temp;

        // 按 \n 拆分消息
        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string message = buffer.substr(0, pos);
            std::cout << "Server: " << message << '\n';
            buffer.erase(0, pos + 1);
        }
    }
}


int main() {
    int clientFd = socket(AF_INET, SOCK_STREAM, 0);
    //创建客户端的套接字
    if (clientFd < 0) {
        std::cout << "socket create failed\n";
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    //确定使用ipv4协议
    serverAddr.sin_port = htons(5555);
    //服务端端口为5555
    if (inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr) <= 0) {
        //把 IPv4 字符串形式的 127.0.0.1，转换成网络能理解的二进制格式，
        //并存入 serverAddr.sin_addr 中。”
        //客户端要用127.0.0.1这个地址来访问服务端
        std::cout << "invalid address\n";
        close(clientFd);
        return 1;
    }

    if (connect(clientFd, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        //客户端的socket，要连接服务端，服务端的信息在serverAddr中

        std::cout << "connect failed\n";
        close(clientFd);
        return 1;
    }
    // 创建接收线程，让它独立运行
    std::thread receiver(receiveMessages, clientFd);
    const char* message = "message\n";
    for (int i = 0; i < 3; i++) {
        send(clientFd, message, strlen(message), 0);
        //发送数据，计算长度要用strlen！
        //usleep(10000);
    }
    std::cout << "message sent\n";
    shutdown(clientFd, SHUT_WR);
    // 等待接收线程结束（重要！）
    receiver.join();  // 这会让主线程等接收线程执行完
    close(clientFd);

    return 0;
}
