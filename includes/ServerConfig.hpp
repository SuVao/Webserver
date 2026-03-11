#ifndef SERVERCONFIG_HPP
#define SERVERCONFIG_HPP

#include "webserv.hpp"
#include "Location.hpp"

class ServerConfig {
private:
    std::string                     _host;
    int                             _port;
    std::vector<std::string>        _serverNames;
    std::string                     _root;
    std::string                     _index;
    std::map<int, std::string>      _errorPages;
    size_t                          _clientMaxBodySize;
    std::vector<Location>           _locations;

public:
    ServerConfig();
    ServerConfig(const ServerConfig& other);
    ServerConfig& operator=(const ServerConfig& other);
    ~ServerConfig();

    // Setters
    void setHost(const std::string& host);
    void setPort(int port);
    void addServerName(const std::string& name);
    void setRoot(const std::string& root);
    void setIndex(const std::string& index);
    void addErrorPage(int code, const std::string& path);
    void setClientMaxBodySize(size_t size);
    void addLocation(const Location& location);

    // Getters
    const std::string& getHost() const;
    int getPort() const;
    const std::vector<std::string>& getServerNames() const;
    const std::string& getRoot() const;
    const std::string& getIndex() const;
    const std::map<int, std::string>& getErrorPages() const;
    std::string getErrorPage(int code) const;
    size_t getClientMaxBodySize() const;
    const std::vector<Location>& getLocations() const;

    // Methods
    const Location* findLocation(const std::string& uri) const;
    bool matchServerName(const std::string& host) const;
};

#endif