#include "server.hpp"
#include <cstdlib>

int main(int argc, char** argv) {
    int port = (argc > 1) ? std::atoi(argv[1]) : 6380;
    Server server(port);
    if (!server.start()) return 1;
    server.run();
    return 0;
}