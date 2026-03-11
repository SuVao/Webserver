#ifndef SERVER_HPP
#define SERVER_HPP

#include "webserv.hpp"
#include "Config.hpp"
#include "Client.hpp"

class Server {
private:
    Config                          _config;
    std::vector<int>                _listenFds;
    std::map<int, Client>           _clients;
    std::vector<struct pollfd>      _pollFds;
    std::map<int, const ServerConfig*> _fdToConfig;
    std::map<int, int>              _cgiFdToClient;
    bool                            _running;
    std::map<int, int> _cgiInFdToClient;
    bool isCgiInputFd(int fd) const;
    void handleCgiInput(int cgiInFd);

    void setupListeningSockets();
    int createSocket(const std::string& host, int port);
    void acceptConnection(int listenFd);
    void handleClient(int fd, short events);
    void handleCgiOutput(int cgiFd);
    void removeClient(int fd);
    void checkTimeouts();
    void updatePollFds();
    const ServerConfig* findServerForRequest(int listenFd, const std::string& host);
    bool isListenFd(int fd) const;
    bool isCgiFd(int fd) const;

public:
    Server();
    Server(const Config& config);
    Server(const Server& other);
    Server& operator=(const Server& other);
    ~Server();

    void init(const std::string& configFile);
    void run();
    void stop();
};

#endif