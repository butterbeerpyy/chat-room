#include <unistd.h>     // for close, shutdown
#include <sys/socket.h> // for socket, bind, listen, accept, connect, send, recv, setsockopt, SOL_SOCKET, SO_REUSEADDR
#include <netinet/in.h> // for sockaddr_in, INADDR_ANY
#include <arpa/inet.h>  // for inet_pton, inet_ntop
#include <cstring>      // for memset
#include <iostream>
#include <string>
#include <utility>      // for std::move
#include "./tcp_socket.hh"

constexpr int MAX_BACKLOG = 16;
constexpr int MAX_BUFSIZE = 1024;

TCPSocket::TCPSocket() 
    : 
    _fd(-1), 
    _ip(""), 
    _port(0) {
    _fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (_fd < 0) {
        std::cerr << "socket: create error." << std::endl;
    }
}

TCPSocket::TCPSocket(const std::string &ip, uint16_t port) 
    : 
    _fd(-1), 
    _ip(ip), 
    _port(port) {
    _fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (_fd < 0) {
        std::cerr << "socket: create error." << std::endl;
    }
}

TCPSocket::TCPSocket(int fd, const std::string &ip, uint16_t port) 
    : 
    _fd(fd), 
    _ip(ip), 
    _port(port) {}

TCPSocket::TCPSocket(const TCPSocket &sock) 
    :
    _fd(sock.fd()), 
    _ip(sock.ip()), 
    _port(sock.port()) {}

TCPSocket::TCPSocket(TCPSocket &sock) 
    : 
    _fd(sock.fd()), 
    _ip(sock.ip()), 
    _port(sock.port()) {}

TCPSocket::TCPSocket(TCPSocket&& sock) 
    :
    _fd(std::move(sock._fd)), 
    _ip(std::move(sock._ip)),
    _port(std::move(sock._port)) {}

TCPSocket::~TCPSocket() { close(_fd); }

// to bind a name to the socket, and make it reusable
// return 0 on success; otherwise, return -1
int TCPSocket::socket_bind() {
    // 1. 设置 SO_REUSEADDR 选项
    int optval = 1;
    int ret = setsockopt(_fd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));
    if (ret < 0) {
        std::cerr << "socket: setsockopt error." << std::endl;
        return -1;
    }

    // 2. 准备 sockaddr_in 结构体
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr)); // 清零
    serv_addr.sin_family = AF_INET;     
    serv_addr.sin_port = htons(_port);  

    if (_ip == "") {
        serv_addr.sin_addr.s_addr = htonl(INADDR_ANY); // 监听所有可用网络接口
    } else {
        ret = inet_pton(AF_INET, _ip.c_str(), &serv_addr.sin_addr);
        if (ret <= 0) {
            std::cerr << "socket: inet_pton error." << std::endl;
            return -1;
        }
    }

    // 3. 调用 bind()
    ret = bind(_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    if (ret < 0) {
        std::cerr << "socket: bind error." << std::endl;
    }
    return ret;
}

// to mark the socket as ready to accept incoming connections
// please use MAX_BACKLOG as the backlog argument
// return 0 on success; otherwise, return -1
int TCPSocket::socket_listen() {
    int ret = listen(_fd, MAX_BACKLOG);

    if (ret < 0) {
        std::cerr << "socket: listen error." << std::endl;
    }
    return ret;
}

// try to connect remote socket through ``ip'' and ``port''
// return 0 on success; otherwise, return -1
int TCPSocket::socket_connect(const std::string &ip, uint16_t port) {
    // 1. 准备 sockaddr_in 结构体
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr)); // 清零
    serv_addr.sin_family = AF_INET;           // IPv4
    serv_addr.sin_port = htons(port);         // 端口号

    // 2. 将点分十进制的 IP 地址转换为网络字节序
    int ret = inet_pton(AF_INET, ip.c_str(), &serv_addr.sin_addr);
    if (ret <= 0) {
        std::cerr << "socket: inet_pton error." << std::endl;
        return -1;
    }

    // 3. 调用 connect() 尝试建立连接
    ret = connect(_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    
    if (ret < 0) {
        std::cerr << "socket: connect error." << std::endl;
    } else {
        // 如果连接成功，更新本 TCPSocket 对象的 IP 和端口信息
        _ip = ip;
        _port = port;
    }
    return ret;
}

// to accept an incoming connection
// return a pointer to TCPSocket as the new socket
TCPSocketPtr TCPSocket::socket_accept() {
    // 1. 准备用于存储客户端信息的结构体
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    
    // 2. 调用 accept() 接受连接，返回新的连接描述符 connfd
    int connfd = accept(_fd, (struct sockaddr *)&client_addr, &client_len);

    std::string ip = "";
    uint16_t port = 0;
    
    if (connfd < 0) {
        std::cerr << "socket: accept error." << std::endl;
        return std::make_shared<TCPSocket>(-1, ip, port);
    }
    
    // 3. 提取新连接的 IP 和端口信息
    char client_ip[INET_ADDRSTRLEN];
    // 将网络字节序的 IP 地址转换为点分十进制字符串
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
    ip = client_ip;
    // 将网络字节序的端口号转换为主机字节序
    port = ntohs(client_addr.sin_port);

    // 4. 返回一个新的 TCPSocket 对象，封装新的文件描述符、IP 和端口
    return std::make_shared<TCPSocket>(connfd, ip, port);
}

// to receive a message
// please use MAX_BUFSIZE as the buffer's size
// return the msg received on success; otherwise, return an empty string
std::string TCPSocket::socket_recv() {
    char buffer[MAX_BUFSIZE] = {0};

    // 调用 recv() 接收数据
    // ret 存储接收到的字节数
    int ret = recv(_fd, buffer, MAX_BUFSIZE - 1, 0);

    std::string msg = "";
    if (ret < 0) {
        std::cerr << "socket: recv error." << std::endl;
    } else if (ret == 0) {
        // 连接已关闭 (EOF)
        // 保持 msg 为空字符串
    } else {
        // 成功接收 ret 字节的数据
        // 将接收到的数据从 buffer 复制到 string
        msg.assign(buffer, ret);
    }
    return msg;
}

// to send a message which is ``msg''
// return 0 on success; otherwise, return -1
int TCPSocket::socket_send(const std::string &msg) {
    // 调用 send() 发送数据
    // 保证发送完整 msg.size() 字节的数据
    ssize_t bytes_sent = send(_fd, msg.c_str(), msg.size(), 0);
    
    int ret = (bytes_sent == (ssize_t)msg.size()) ? 0 : -1;

    if (ret < 0) {
        std::cerr << "socket: send error." << std::endl;
    }
    return ret;
}
// return the file descriptor
int TCPSocket::fd() const {
    return _fd;
}

// return a string indicating the ip
std::string TCPSocket::ip() const {
    return _ip;
}

// return a unsigned integer indicating the port
uint16_t TCPSocket::port() const {
    return _port;
}
int TCPSocket::socket_shutdown() {
    int ret = shutdown(_fd, SHUT_RDWR);
    return ret;
}

std::ostream& operator<<(std::ostream &output, const TCPSocket &sock) {
    output << sock.ip() << ":" << sock.port();
    return output;
}

bool TCPSocket::operator<(const TCPSocket &sock) const {
    return fd() < sock.fd();
}