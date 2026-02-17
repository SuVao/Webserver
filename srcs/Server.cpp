#include "Server.hpp"

Server::Server(const ServerConfig& config, int socket) 
	: _fd(socket), _config(config)
{
}

int Server::getFd() const 
{
	return _fd;
}

const ServerConfig& Server::getConfig() const
{
	return _config;
}