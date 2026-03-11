#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "webserv.hpp"
#include "Request.hpp"
#include "Response.hpp"
#include "CGI.hpp"
#include "ServerConfig.hpp"

enum ClientState {
    READING_REQUEST,
    PROCESSING,
    WRITING_RESPONSE,
    CGI_RUNNING,
    CLOSED
};

class Client {
private:
    int                         _fd;
    std::string                 _ip;
    int                         _port;
    Request                     _request;
    Response                    _response;
    ClientState                 _state;
    time_t                      _lastActivity;
    const ServerConfig*         _serverConfig;
    std::string                 _responseBuffer;
    size_t                      _bytesSent;
    CGI*                        _cgi;
    bool                        _keepAlive;
    int                         _responseFileFd;
    std::string                 _responseFilePath;
    size_t                      _responseFileRemaining;

    void    cleanupResponseFile();
    bool    prepareCgiFileResponse();

    void processRequest();
    void handleGet();
    void handlePost();
    void handleDelete();
    void handleCgi(const std::string& cgiPath, const std::string& scriptPath);
    std::string resolvePath(const std::string& uri);
    const Location* findLocation();

public:
    Client();
    Client(int fd, const std::string& ip, int port);
    Client(const Client& other);
    Client& operator=(const Client& other);
    ~Client();

    bool readData();
    bool writeData();
    void processCgiRead();
    void handleCgiTimeout();
    void setServerConfig(const ServerConfig* config);
    void updateActivity();
    bool isTimedOut(int timeout) const;

    int getFd() const;
    ClientState getState() const;
    Request& getRequest();
    Response& getResponse();
    CGI* getCgi();
    bool hasDataToSend() const;
    bool isKeepAlive() const;
    void reset();
    void close();
    void handlePut();
};

#endif