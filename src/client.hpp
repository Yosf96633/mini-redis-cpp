#pragma once
#include <sys/socket.h>
#include <string>

class Client {
public:
    explicit Client(int fd);
    ~Client();

    int fd() const { return fd_; }
    void closeFd();

    // Returns false when the client should be dropped.
    bool onReadable();

private:
    int fd_;
    bool sendAll(const char* data, size_t len);
};