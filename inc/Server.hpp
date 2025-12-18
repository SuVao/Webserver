
#pragma once

#include "Config.hpp"
#include <map>
#include "Client.hpp"

class Server {
private:
    int                         _fd;
    ServerConfig                _config;
    std::map<int, Client>       _clients;

public:
    Server(const ServerConfig &config);
    int  getFd() const;

    void acceptClient();
    void handleClient(int fd);
};
