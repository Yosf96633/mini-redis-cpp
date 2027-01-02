#pragma once
#include <string>

class Client {
public:
    explicit Client(int fd);
    ~Client();

    int fd() const { return fd_; }
    bool hasPendingSend() const { return !send_buf_.empty(); }

    bool onReadable();
    bool flushSend();

private:
    int fd_;
    std::string send_buf_;
};