//
// Created by 王有鹏 on 2026/4/22.
// 多客户端聊天室客户端
//
#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
// 运行标志使用 std::atomic，需要显式包含这个头文件
#include <atomic>

std::atomic<bool> running{true};

void receiveMessages(int clientFd) {
    std::string buffer;
    //消息处理
    char temp[1024];
    //消息缓冲区，处理粘包现象
    while (running) {
        int bytes = recv(clientFd, temp, sizeof(temp) - 1, 0);
        if (bytes <= 0) {
            std::cout << "\nDisconnected from server\n";
            running = false;
            break;
        }

        temp[bytes] = '\0';
        //接收到一条消息放进缓冲区中，添加\0让他成为合法的数据
        buffer += temp;

        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string message = buffer.substr(0, pos);
            //将消息进行切分，从buffer下标0处切分pos个（也就是到pos-1处
            std::cout << message << '\n';
            buffer.erase(0, pos + 1);
        }
    }
}

int main() {
    int clientFd = socket(AF_INET, SOCK_STREAM, 0);
    if (clientFd < 0) {
        std::cout << "socket create failed\n";
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5555);
    if (inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr) <= 0) {
        std::cout << "invalid address\n";
        close(clientFd);
        return 1;
    }

    if (connect(clientFd, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cout << "connect failed\n";
        close(clientFd);
        return 1;
    }

    std::cout << "Connected to chat server. Type your messages (press Enter to send)\n";
    std::cout << "Type '/quit' to exit\n";


    //连接成功，创建线程专门接收消息
    // 主线程负责读取用户输入并发送
    std::string nick;
    std::cout<<"请输入名称\n";
    std::getline(std::cin, nick);
    send(clientFd,("NICK:"+nick+"\n").c_str(),("NICK:"+nick+"\n").size(), 0);
    std::cout<<"名称已设置，欢迎:"<<'\n';
    std::thread receiver(receiveMessages, clientFd);
    std::string input;
    while (running) {
        std::getline(std::cin, input);
        //读取一整行，直到遇到换行符
        if (input == "/quit") {
            running = false;
            break;
        }
        input += '\n';
        send(clientFd, input.c_str(), input.size(), MSG_NOSIGNAL);
    }

    shutdown(clientFd, SHUT_WR);
    receiver.join();
    close(clientFd);

    return 0;
}
