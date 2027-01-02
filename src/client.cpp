#include "client.hpp"
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <iostream>

Client::Client(int fd) : fd_(fd) {}

Client::~Client() {
    if (fd_ != -1) close(fd_);
}

bool Client::flushSend() {
    while (!send_buf_.empty()) {
        ssize_t n = send(fd_, send_buf_.data(), send_buf_.size(), MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return true;   // kernel buffer full, try later
            if (errno == EINTR)
                continue;
            return false;      // EPIPE, ECONNRESET, etc.
        }
        if (n == 0) return false;
        send_buf_.erase(0, static_cast<size_t>(n));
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

        send_buf_.append("GOT IT", 6);
        return flushSend();
    }
    if (r == 0) {
        std::cout << "Client " << fd_ << " disconnected" << std::endl;
        return false;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK) return true;
    if (errno == EINTR) return true;

    perror("recv");
    return false;
}