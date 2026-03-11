#ifndef CONFIG_HPP
#define CONFIG_HPP

#include "webserv.hpp"
#include "ServerConfig.hpp"

class Config {
private:
    std::vector<ServerConfig>   _servers;

    size_t findMatchingBrace(const std::string& content, size_t openPos);
    void parseServerContent(const std::string& content, ServerConfig& server);
    void parseLocationContent(const std::string& content, Location& location);
    void parseServerBlock(std::ifstream& file, ServerConfig& server, int& lineNum);
    void parseLocationBlock(std::ifstream& file, Location& location, int& lineNum);
    void parseDirective(const std::string& line, ServerConfig& server);
    void parseLocationDirective(const std::string& line, Location& location);

public:
    Config();
    Config(const std::string& filename);
    Config(const Config& other);
    Config& operator=(const Config& other);
    ~Config();

    void parse(const std::string& filename);
    const std::vector<ServerConfig>& getServers() const;
    const ServerConfig* findServer(const std::string& host, int port) const;
    void validate() const;
};

#endif