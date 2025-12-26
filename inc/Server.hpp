
#pragma once

#include "Config.hpp"
#include <map>
#include "Client.hpp"
#include <iostream>
#include <vector>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <fcntl.h>
#include <ostream>

class Server {
private:
    int                         _fd;
    ServerConfig                _config;
    std::map<int, Client>       _clients;

public:
    Server(const ServerConfig &config, int socket);
    int  getFd() const;

    void acceptClient();
    void handleClient(int fd);
};
