
#include "Server.hpp"

Server::Server(const ServerConfig& config) : _config(config)
{
	//_fd = 0;
}
int Server::getFd() const 
{
	return _fd;
}

