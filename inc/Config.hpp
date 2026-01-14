
#pragma once

#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <arpa/inet.h>


struct Location 
{
	std::string					path;
	std::vector<std::string>	methods;
	std::string					root;
	std::string					index;
	bool						cgi;
	std::string					cgi_pass;
	std::string					upload_dir;
};


struct ServerConfig 
{
	int						port;
	std::string				host;
	std::string				root;
	std::string				index;
	std::vector<Location>	locations;
};


class Config 
{
private:
	std::vector<ServerConfig> _servers;

public:
	Config(char *av);
	void parseLine(const std::string &line, ServerConfig &server);
	Location* findLocation(ServerConfig& server, std::string requestPath);

	const ServerConfig& getServers(int index) const;
};
