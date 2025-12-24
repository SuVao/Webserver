
#pragma once

#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>


struct Location {
    std::string                 path;
    std::vector<std::string>    methods;
    std::string                 root;
    std::string                 index;
    bool                        cgi;
    std::string                 cgi_pass;
    std::string                 upload_dir;
};


struct ServerConfig {
    int                     port;
    std::string             host;
    std::string             root;
    std::string             index;
    std::vector<Location>   locations;
};


class Config {
private:
    std::vector<ServerConfig> _servers;

public:
	Config(char *av);
 //   void parse(const std::string &path);
void parseLine(const std::string &line, ServerConfig &server);

    const std::vector<ServerConfig>& getServers() const;
};
