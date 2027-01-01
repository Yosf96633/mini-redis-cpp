#include <iostream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include <cerrno>

using namespace std;

const int port = 6380;

int main()
{
    // 1. Create a listener socket
    int listner_fd = socket(AF_INET, SOCK_STREAM, 0);
    int epfd = epoll_create1(0);

    if (epfd == -1)
    {
        perror("epoll_create1");
        return -1;
    }

    if (listner_fd == -1)
    {
        perror("listner");
        return -1;
    }

    int opt = 1;
    setsockopt(listner_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 2. Bind to address
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // 127.0.0.1
    address.sin_port = htons(port);

    if (bind(listner_fd, (sockaddr *)&address, sizeof(address)) < 0)
    {
        perror("bind");
        return -1;
    }

    if (listen(listner_fd, 5) < 0)
    {
        perror("lsiten");
        return -1;
    }

    cout << "Server is listening on port 6380." << endl;

    epoll_event ev;
    ev.events = EPOLLIN;     // Listen for read events
    ev.data.fd = listner_fd; // Associate socket fd
    int flags = fcntl(listner_fd, F_GETFL, 0);
    if (flags == -1)
    {
        perror("fcntl F_GETFL");
        return 1;
    }
    if (fcntl(listner_fd, F_SETFL, flags | O_NONBLOCK) == -1)
    {
        perror("fcntl F_SETFL");
        return 1;
    }
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, listner_fd, &ev) == -1)
    {
        perror("epoll_ctl");
        return 1;
    }
    struct epoll_event events[10];
    while (1)
    {
        int n = epoll_wait(epfd, events, 10, -1);

        if (n == -1)
        {
            if (errno == EINTR)
                continue; // interrupted by signal, retry
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; ++i)
        {
            int fd = events[i].data.fd; // ✅ use events[i]

            if (fd == listner_fd)
            {
                // Accept all pending connections (loop handles edge-triggered)
                while (1)
                {
                    int conn_fd = accept(listner_fd, NULL, NULL);
                    if (conn_fd == -1)
                    {
                        if (errno == EAGAIN || errno == EWOULDBLOCK)
                            break;
                        perror("accept");
                        break;
                    }

                    // Set non-blocking (recommended for epoll)
                    int flags = fcntl(conn_fd, F_GETFL, 0);
                    fcntl(conn_fd, F_SETFL, flags | O_NONBLOCK);

                    // Add new client socket to epoll
                    struct epoll_event ev;
                    ev.events = EPOLLIN; // or just EPOLLIN for level-triggered
                    ev.data.fd = conn_fd;

                    if (epoll_ctl(epfd, EPOLL_CTL_ADD, conn_fd, &ev) == -1)
                    {
                        perror("epoll_ctl ADD");
                        close(conn_fd);
                    }
                }
            }
            else
            {
                // Handle client socket (data ready, EOF, or error)
                char buf[1024];
                ssize_t r = recv(fd, buf, sizeof(buf), 0);

                if (r > 0)
                {
                    cout << "Client " << fd << " : " << buf << endl;
                    const char *reply = "GOT IT";
                    ssize_t s = send(fd, reply, strlen(reply), MSG_NOSIGNAL);
                    if (s == -1)
                    {
                        if (errno == EAGAIN || errno == EWOULDBLOCK)
                        {
                            continue;
                        }
                        else
                        {
                            // Case 2: fatal — peer gone or socket broken
                            // EPIPE, ECONNRESET, EBADF, ENOTCONN, ...
                            perror("send");
                            epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL);
                            close(fd);
                        }
                    }
                }
                else if (r == 0)
                {
                    // Client closed connection
                    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL);
                    close(fd);
                }
                else
                {
                    if (errno == EAGAIN || errno == EWOULDBLOCK)
                        continue; // no more data (edge-triggered)
                    perror("read");
                    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL);
                    close(fd);
                }
            }
        }
    }
}