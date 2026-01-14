
#pragma once 

#include "Server.hpp"
#include "CGI.hpp"
#include "Config.hpp"

class Webserv {
private:
	Config					_config;
	std::vector<Server>		_servers;
	bool					stop;

public:
	Webserv(char *av);
	int createSocket(const ServerConfig &cfg);
	void init();
	void run();
	void handleRequest(int client_fd, Request& req);
};
