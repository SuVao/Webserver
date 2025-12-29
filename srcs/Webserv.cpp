
#include "Webserv.hpp"

Webserv::Webserv(char *av) : _config(av), stop(true)
{

}

int Webserv::createSocket(const ServerConfig &cfg)
{
	int fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd < 0)
		throw std::runtime_error("socket failed");
	int opt = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(cfg.port);
	if (cfg.host.empty() || cfg.host == "0.0.0.0")
		addr.sin_addr.s_addr = INADDR_ANY;
	else
		addr.sin_addr.s_addr = inet_addr(cfg.host.c_str());
	if (bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0)
		throw std::runtime_error("bind failed");
	return fd;
}

void Webserv::init()
{

}


void Webserv::run()
{
	int server_fd = createSocket(_config.getServers(0));
	if (server_fd < 0)
		throw std::runtime_error("socket error");

	if (listen(server_fd, SOMAXCONN) < 0)
		throw std::runtime_error("listen failed");

	std::cout << "Server listening on port "
			  << _config.getServers(0).port << std::endl;

	while (true)
	{
		int client_fd = accept(server_fd, NULL, NULL);
		if (client_fd < 0)
		{
			std::perror("accept");
			continue;
		}

		char buffer[4096];
		std::memset(buffer, 0, sizeof(buffer));

		ssize_t bytes = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
		if (bytes > 0)
		{
			std::cout << "REQUEST RECEBIDA:\n";
			std::cout << buffer << std::endl;
		}

		close(client_fd);
	}
}
