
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


void Webserv::run()
{
	
	while(stop)
	{
		int fd = socket(AF_INET, SOCK_STREAM, 0);
		if (fd < 0)
			throw std::runtime_error("socket error\n");
		Server MainServer(_config.getServers(0), fd);
		//bind(fd, _config.getServers(0).port, );
		
		std::cout << "aqui\n";
		stop = false;
	}
}
