#pragma once
#include <unordered_map>
#include <memory>
#include "client.hpp"

class Server {
public:
    explicit Server(int port);
    ~Server();

    bool start();
    void run();

private:
    int port_;
    int listener_fd_ = -1;
    int epfd_ = -1;
    std::unordered_map<int, std::unique_ptr<Client>> clients_;

    bool setNonBlocking(int fd);
    bool addToEpoll(int fd, uint32_t events);
    void handleAccept();
    void handleClient(int fd);
    void removeClient(int fd);
};