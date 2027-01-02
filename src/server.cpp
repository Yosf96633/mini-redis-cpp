#include "server.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <iostream>

Server::Server(int port) : port_(port) {}

Server::~Server() {
    clients_.clear(); // ~Client closes fds
    if (listener_fd_ != -1) close(listener_fd_);
    if (epfd_ != -1) close(epfd_);
}

bool Server::setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) return false;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK) != -1;
}

bool Server::addToEpoll(int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    return epoll_ctl(epfd_, EPOLL_CTL_ADD, fd, &ev) != -1;
}

void Server::updateEpollOut(int fd, Client* c) {
    epoll_event ev{};
    ev.events = EPOLLIN | (c->hasPendingSend() ? EPOLLOUT : 0);
    ev.data.fd = fd;
    if (epoll_ctl(epfd_, EPOLL_CTL_MOD, fd, &ev) == -1) {
        perror("epoll_ctl MOD");
    }
}

bool Server::start() {
    listener_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listener_fd_ == -1) { perror("socket"); return false; }

    int opt = 1;
    setsockopt(listener_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port_);

    if (bind(listener_fd_, (sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        return false;
    }

    if (listen(listener_fd_, SOMAXCONN) < 0) {
        perror("listen");
        return false;
    }

    if (!setNonBlocking(listener_fd_)) {
        perror("fcntl listener");
        return false;
    }

    epfd_ = epoll_create1(0);
    if (epfd_ == -1) { perror("epoll_create1"); return false; }

    if (!addToEpoll(listener_fd_, EPOLLIN)) {
        perror("epoll_ctl listener");
        return false;
    }

    std::cout << "Server listening on port " << port_ << std::endl;
    return true;
}

void Server::run() {
    epoll_event events[64];
    while (true) {
        int n = epoll_wait(epfd_, events, 64, -1);
        if (n == -1) {
            if (errno == EINTR) continue;
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; ++i) {
            int fd = events[i].data.fd;
            uint32_t ev = events[i].events;

            if (fd == listener_fd_) {
                handleAccept();
            } else {
                handleClient(fd, ev);
            }
        }
    }
}

void Server::handleAccept() {
    while (true) {
        int conn_fd = accept(listener_fd_, nullptr, nullptr);
        if (conn_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            if (errno == EINTR) continue;
            perror("accept");
            break;
        }

        if (!setNonBlocking(conn_fd)) {
            perror("fcntl client");
            close(conn_fd);
            continue;
        }

        if (!addToEpoll(conn_fd, EPOLLIN)) {
            perror("epoll_ctl client");
            close(conn_fd);
            continue;
        }

        clients_[conn_fd] = std::make_unique<Client>(conn_fd);
    }
}

void Server::handleClient(int fd, uint32_t events) {
    auto it = clients_.find(fd);
    if (it == clients_.end()) return;
    Client* c = it->second.get();

    bool alive = true;

    if (events & EPOLLIN) {
        alive = c->onReadable();
    }
    if (alive && (events & EPOLLOUT)) {
        alive = c->flushSend();
    }
    if (!alive) {
        removeClient(fd);
        return;
    }

    updateEpollOut(fd, c);
}

void Server::removeClient(int fd) {
    epoll_ctl(epfd_, EPOLL_CTL_DEL, fd, nullptr);
    clients_.erase(fd); // ~Client closes fd
}