
#pragma once 

#include "Server.hpp"

#include "Config.hpp"

class Webserv {
private:
    Config                    _config;
    std::vector<Server>       _servers;

public:
    Webserv(char **av);
    void init();
    void run();
};
