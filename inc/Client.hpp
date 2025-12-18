
#pragma once 

#include "Config.hpp"
#include "Request.hpp"

class Client {
private:
    int         _fd;
    std::string _buffer;
    Request     _request;

public:
    Client(int fd);

    bool receive();
    bool requestComplete() const;
    void processRequest(const ServerConfig &config);
};
