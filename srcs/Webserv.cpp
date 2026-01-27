
#include "Webserv.hpp"

int stop_g = 1;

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

void Webserv::cleanUp()
{

}

static void handling(int sig)
{
	(void)sig;
	stop_g = 0;
}

bool Webserv::getStop() const
{
	return stop;
}

void Webserv::setStop(bool status) 
{
	stop = status;	
}

void Webserv::run()
{
	Server main(_config.getServers(0), createSocket(_config.getServers(0)));
	if (listen(main.getFd(), SOMAXCONN) < 0)
		throw std::runtime_error("listen failed");
	
	fd_set master_fds, read_fds, write_fds;
	FD_ZERO(&master_fds);
	FD_SET(main.getFd(), &master_fds);

	signal(SIGINT, handling);
	int max_fd = main.getFd();
	std::cout << "Server listening on port " << _config.getServers(0).port << std::endl;	
	while (getStop())
	{
		read_fds = master_fds;
		write_fds  = master_fds;
		if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) < 0) 
		{
			if (stop_g == 0)
				break;
			std::perror("select");
			continue;
		}	
		for (int i = 0; i <= max_fd; i++)
		{
			if (FD_ISSET(i, &read_fds))
			{
				if (i == main.getFd())
				{
					int client_fd = accept(main.getFd(), NULL, NULL);
					if (client_fd >= 0) 
					{
						FD_SET(client_fd, &master_fds);
						if (client_fd > max_fd) max_fd = client_fd;
						std::cout << "Novo cliente conectado: " << client_fd << std::endl;
					}
				}
				else
				{
					char buffer[4096];
					std::memset(buffer, 0, sizeof(buffer));

					ssize_t bytes = recv(i, buffer, sizeof(buffer) - 1, 0);	
					if (bytes > 0) 
					{
						Request mainRequest(buffer);

						//if (mainRequest.)
						///* if (mainRequest.getMethod() == "POST")
						//{
						//	CGI _cgi();
						//} */
						std::cout << mainRequest.getMethod() << " | " << mainRequest.getPath() << '\n';

						std::string response = "HTTP/1.1 200 OK\r\n"
											   "Content-Length: \r\n"
											   "Content-Type: text/plain\r\n"
											   "Connection: close\r\n"
											   "\r\n"
											   "Hello World!";
						send(i, response.c_str(), response.length(), 0);

						close(i);
						FD_CLR(i, &master_fds);
					}
				}
			}
		}
	}
	for (int i = 0; i < FD_SETSIZE; ++i) 
	{
		if (FD_ISSET(i, &master_fds))
    		close(i);
	}
}

/* void Webserv::handleRequest(int client_fd, Request &req)
{
	std::string path = req.getPath();

	// Verifica se a rota ou extensão está configurada como CGI
	if (isCgiRequest(path)) 
	{
		CGI cgi(path, getInterpreter(path));
	
		if (req.getMethod() == "POST")
		{
			// Prepara pipes para enviar o body
			cgi.start(req); 
		}
		else
		{
			// Apenas executa e colhe o resultado
			cgi.start(req);
		}
	} 
	else 
	{
		// Trata como ficheiro estático (index.html, etc)
		serveStaticFile(client_fd, path);
	}
} */