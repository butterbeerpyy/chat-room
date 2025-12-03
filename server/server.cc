#include "./server.hh"

// 引入所需的头文件
#include <mutex>
#include <iostream>
#include <vector>
#include <algorithm> // for std::for_each (optional, but good practice)

Server::Server(TCPSocketPtr sock) 
    :
    _sock(sock), 
    _client_socks(std::set<TCPSocketPtr>()) {}

Server::~Server() {}

int Server::bind() {
    return _sock->socket_bind();
}

int Server::listen() {
    return _sock->socket_listen();
}

TCPSocketPtr Server::accept() {
    return _sock->socket_accept();
}

std::string Server::recv(TCPSocketPtr client_sock) {
    // count() 已经使用了互斥锁，所以这里是安全的
    if (count(client_sock)) {
        return client_sock->socket_recv();
    } else {
        std::cerr << "server: can't find this client " << *client_sock << "." <<std::endl;
        return "";
    }
}
    
int Server::send(TCPSocketPtr client_sock, const std::string &msg) {
    // count() 已经使用了互斥锁，所以这里是安全的
    if (count(client_sock)) {
        return client_sock->socket_send(msg);
    } else {
        std::cerr << "server: can't find this client " << *client_sock << "." <<std::endl;
        return -1;
    }
}

// send ``msg'' to some clients: ``client_socks''
void Server::send(std::vector<TCPSocketPtr> &client_socks, const std::string &msg) {
    // 迭代局部变量 client_socks (std::vector)，不需要加锁
    for (const auto& client : client_socks) {
        // 调用单客户端 send，它内部会检查 count() 并加锁
        send(client, msg);
    }
}

// send ``msg'' to all clients connected to this server
void Server::send_all(const std::string &msg) {
    // 1. 加锁：因为需要迭代共享资源 _client_socks (std::set)
    std::unique_lock<std::mutex> lock(_mtx);
    
    // 2. 遍历所有客户端并发送
    for (const auto& client : _client_socks) {
        // 注意：这里调用的 send 是 TCPSocketPtr->socket_send(msg)，
        // 因为我们已经在锁内，并且 client 确定在集合中，可以绕过 Server::send(TCPSocketPtr, ...) 的 count 检查，直接调用底层的 socket_send。
        // 但为了代码简洁和依赖性管理，我们可以直接调用底层的 send
        client->socket_send(msg);
    }
}

// add the client ``client_sock'' to ``_client_socks''
void Server::add_client(TCPSocketPtr client_sock) {
    // 1. 加锁：对共享资源 _client_socks 进行写操作
    std::unique_lock<std::mutex> lock(_mtx);

    // 2. 插入客户端套接字
    _client_socks.insert(client_sock);

    // 锁在 unique_lock 离开作用域时自动释放
}

// delete the client ``client_sock'' from ``_client_socks''
// and shutdown the corresponding socket
void Server::del_client(TCPSocketPtr client_sock) {
    // 1. 加锁：对共享资源 _client_socks 进行写操作
    std::unique_lock<std::mutex> lock(_mtx);

    // 2. 从集合中移除客户端套接字
    _client_socks.erase(client_sock);
    
    // 3. 关闭对应的套接字
    // 即使套接字已被移除，指针 client_sock 仍然有效，可以调用其成员函数
    client_sock->socket_shutdown();
    
    // 锁在 unique_lock 离开作用域时自动释放
}

bool Server::count(TCPSocketPtr client_sock) {
    std::unique_lock<std::mutex> lock(_mtx);
    return _client_socks.count(client_sock);
}

int Server::shutdown() {
    std::unique_lock<std::mutex> lock(_mtx);
    for (auto client : _client_socks) {
        client->socket_shutdown();
    }
    int ret = _sock->socket_shutdown();
    return ret;
}

void Server::push_msg(const std::string &msg) {
    _msg_queue.push_msg(msg);
}

std::string Server::pop_msg() {
    return _msg_queue.pop_msg();
}

TCPSocketPtr Server::sock() { return _sock; }