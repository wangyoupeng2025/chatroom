//
// Created by 王有鹏 on 2026/4/22.
//
#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main() {
    //创建套接字
    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    //                    ipv4协议，tcp连接，自动匹配默认协议
    if (serverFd < 0) {
        std::cout << "socket create failed\n";
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    //确认要用ipv4协议通信
    serverAddr.sin_port = htons(5555);
    //绑定的端口号
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    //指定ip为本机任意可用ip地址
    //意思是只要是这台电脑可用的ip地址，客户端都可以通过这些地址连接我服务端

    if (bind(serverFd, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cout << "bind failed\n";
        close(serverFd);
        return 1;
    }

    if (listen(serverFd, 1) < 0) {
        std::cout << "listen failed\n";
        close(serverFd);
        return 1;
    }

    std::cout << "Server is listening on port 5555...\n";

    int clientFd = accept(serverFd, nullptr, nullptr);
    //socket就像前台，只负责接收
    //accept将socket收到的通讯请求转到clientFd上
    //这样socket接着负责接收请求，由client处理具体的信息传递
    if (clientFd < 0) {
        std::cout << "accept failed\n";
        close(serverFd);
        return 1;
    }

    std::string buffer;
    while (1) {
        char temp[1024];
        //数据缓冲区
        int bytes = recv(clientFd, temp, sizeof(temp) - 1, 0);
        //将接收到的数据放入buffer缓存区中，最多接受buffer-1个，最后一位是\0
        //>0成功接受
        //=0客户端挂断
        //<0接收失败

        if (bytes<=0) {
            std::cout << "Client disconnected\n";
            break;
        }
        temp[bytes] = '\0';
        buffer += temp;

        // 按 \n 拆分消息
        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string message = buffer.substr(0, pos);
            std::cout << "Received: " << message << '\n';
            buffer.erase(0, pos + 1);
            //回复客户端
            send(clientFd, "ok well done\n", strlen("ok well down\n"), 0);
        }
        // buffer 中剩余的是不完整的半条消息，保留到下次循环
    }

    close(clientFd);
    close(serverFd);
    return 0;
}