#include "client.hpp"
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <iostream>

Client::Client(int fd) : fd_(fd) {}

Client::~Client() { closeFd(); }

void Client::closeFd() {
    if (fd_ != -1) {
        close(fd_);
        fd_ = -1;
    }
}

bool Client::sendAll(const char* data, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(fd_, data + total, len - total, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) return true; // try later (needs EPOLLOUT)
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        total += static_cast<size_t>(n);
    }
    return true;
}

bool Client::onReadable() {
    char buf[1024];
    ssize_t r = recv(fd_, buf, sizeof(buf), 0);

    if (r > 0) {
        std::cout << "Client " << fd_ << " : ";
        std::cout.write(buf, r);
        std::cout << std::endl;

        const char* reply = "GOT IT";
        return sendAll(reply, std::strlen(reply));
    }
    if (r == 0) {
        std::cout<<fd_<<" closed !"<<std::endl;
        return false; 
    }
    return false;                       // clean disconnect
    if (errno == EAGAIN || errno == EWOULDBLOCK) return true;
    if (errno == EINTR) return true;
    perror("recv");
    return false;
}