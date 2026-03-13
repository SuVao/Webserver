#include "Server.hpp"
#include "Utils.hpp"

Server::Server() : _running(false) {}

Server::Server(const Config& config) : _config(config), _running(false) {}

Server::Server(const Server& other) 
{
	*this = other;
}

Server& Server::operator=(const Server& other)
{
	if (this != &other)
	{
		_config = other._config;
		_listenFds = other._listenFds;
		_clients = other._clients;
		_pollFds = other._pollFds;
		_fdToConfig = other._fdToConfig;
		_running = other._running;
	}
	return *this;
}

Server::~Server()
{
	stop();
}

void Server::init(const std::string& configFile)
{
	_config.parse(configFile);
	setupListeningSockets();
}

void Server::setupListeningSockets()
{
	const std::vector<ServerConfig>& servers = _config.getServers();
	std::set<std::pair<std::string, int> > boundAddresses;

	for (size_t i = 0; i < servers.size(); ++i) {
		std::pair<std::string, int> address(servers[i].getHost(), servers[i].getPort());
	
		if (boundAddresses.find(address) != boundAddresses.end())
		{
			std::cout << "Already bound to " << servers[i].getHost() 
					  << ":" << servers[i].getPort() << ", skipping" << std::endl;
			continue;
		}
	
		int fd = createSocket(servers[i].getHost(), servers[i].getPort());
		if (fd == -1)
		{
			throw std::runtime_error("Failed to create socket for " + 
				servers[i].getHost() + ":" + Utils::intToString(servers[i].getPort()));
		}
	
		_listenFds.push_back(fd);
		_fdToConfig[fd] = &servers[i];
		boundAddresses.insert(address);
	
		struct pollfd pfd;
		pfd.fd = fd;
		pfd.events = POLLIN;
		pfd.revents = 0;
		_pollFds.push_back(pfd);
	
		std::cout << "Server listening on http://" << servers[i].getHost() 
			  << ":" << servers[i].getPort() << std::endl;
	}

	if (_listenFds.empty())
	{
		throw std::runtime_error("No listening sockets created");
	}
}
/* 
int Server::createSocket(const std::string& host, int port)
{
	int fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd == -1)
	    return -1;

	int opt = 1;
	if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
	{
	    ::close(fd);
	    return -1;
	}

	if (!Utils::setNonBlocking(fd)) {
	    ::close(fd);
	    return -1;
	}

	struct sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(port);

	if (host == "0.0.0.0" || host.empty())
		addr.sin_addr.s_addr = INADDR_ANY;
	else if (host == "localhost" || host == "127.0.0.1") 
		addr.sin_addr.s_addr = inet_addr("127.0.0.1");
	else 
	{
	    addr.sin_addr.s_addr = inet_addr(host.c_str());
	    if (addr.sin_addr.s_addr == INADDR_NONE) {
	        ::close(fd);
	        return -1;
	    }
	}

	if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) == -1)
	{
		::close(fd);
		return -1;
	}

	if (listen(fd, SOMAXCONN) == -1)
	{
		::close(fd);
		return -1;
	}

	return fd;
} */

int Server::createSocket(const std::string& host, int port) {
    struct addrinfo hints, *res;
    int fd;
    int opt = 1;
    std::string portStr = Utils::intToString(port);

    // Configura os critérios de busca para o getaddrinfo
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;       // Força IPv4 (de acordo com sockaddr_in)
    hints.ai_socktype = SOCK_STREAM; // Protocolo TCP 
    
    // Se o host estiver vazio ou for 0.0.0.0, usamos AI_PASSIVE para escutar em todas as interfaces
    if (host.empty() || host == "0.0.0.0")
        hints.ai_flags = AI_PASSIVE;

    // Resolve o host e a porta 
    const char* hostPtr = (host.empty() || host == "0.0.0.0") ? NULL : host.c_str();
    if (getaddrinfo(hostPtr, portStr.c_str(), &hints, &res) != 0) {
        return -1;
    }

    // Cria o socket usando os dados retornados pelo getaddrinfo 
    fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd == -1) {
        freeaddrinfo(res);
        return -1;
    }

    // Permite reutilizar o endereço (evita o erro "Address already in use") 
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        ::close(fd);
        freeaddrinfo(res);
        return -1;
    }

    // Define como não-bloqueante ANTES do bind/listen (exigência do projeto) [cite: 114, 152]
    if (!Utils::setNonBlocking(fd)) {
        ::close(fd);
        freeaddrinfo(res);
        return -1;
    }

    // Vincula o socket ao endereço/porta 
    if (bind(fd, res->ai_addr, res->ai_addrlen) == -1) {
        ::close(fd);
        freeaddrinfo(res);
        return -1;
    }

    // Libera a memória alocada pelo getaddrinfo logo após o uso 
    freeaddrinfo(res);

    // Coloca o socket em modo de escuta 
    if (listen(fd, SOMAXCONN) == -1) {
        ::close(fd);
        return -1;
    }

    return fd;
}

void Server::run() {
    _running = true;
    
    while (_running && g_running) {
        // Update poll fds for CGI
        updatePollFds();
        
        int ready = poll(&_pollFds[0], _pollFds.size(), 1000);
        
        if (ready == -1) {
            if (!g_running)
                break;
            continue;
        }
        
        // Process events
        for (size_t i = 0; i < _pollFds.size() && ready > 0; ++i) {
            if (_pollFds[i].revents == 0)
                continue;
            
            --ready;
            int fd = _pollFds[i].fd;
            short revents = _pollFds[i].revents;
            
            if (isListenFd(fd)) {
                if (revents & POLLIN) {
                    acceptConnection(fd);
                }
            }
            else if (isCgiInputFd(fd)) {
                handleCgiInput(fd);
            }
            else if (isCgiFd(fd)) {
                handleCgiOutput(fd);
            }
            else {
                handleClient(fd, revents);
            }
        }
        
        checkTimeouts();
    }
}

void Server::updatePollFds() {
    std::vector<struct pollfd> newPollFds;

    _cgiFdToClient.clear();
    _cgiInFdToClient.clear();

    for (size_t i = 0; i < _listenFds.size(); ++i) {
        struct pollfd pfd;
        pfd.fd = _listenFds[i];
        pfd.events = POLLIN;
        pfd.revents = 0;
        newPollFds.push_back(pfd);
    }

    std::map<int, Client>::iterator it;
    for (it = _clients.begin(); it != _clients.end(); ++it) {
        int clientFd = it->first;
        Client& client = it->second;

        if (client.getState() == CGI_RUNNING && client.getCgi()) {
            int inFd = client.getCgi()->getInputFd();
            if (inFd != -1 && !client.getCgi()->isInputClosed()) {
                struct pollfd pfd;
                pfd.fd = inFd;
                pfd.events = POLLOUT;
                pfd.revents = 0;
                newPollFds.push_back(pfd);
                _cgiInFdToClient[inFd] = clientFd;
            }

            int outFd = client.getCgi()->getOutputFd();
            if (outFd != -1) {
                struct pollfd pfd;
                pfd.fd = outFd;
                pfd.events = POLLIN;
                pfd.revents = 0;
                newPollFds.push_back(pfd);
                _cgiFdToClient[outFd] = clientFd;
            }
        }
        else if (client.getState() == READING_REQUEST) {
            struct pollfd pfd;
            pfd.fd = clientFd;
            pfd.events = POLLIN;
            pfd.revents = 0;
            newPollFds.push_back(pfd);
        }
        else if (client.getState() == WRITING_RESPONSE) {
            struct pollfd pfd;
            pfd.fd = clientFd;
            pfd.events = POLLOUT;
            pfd.revents = 0;
            newPollFds.push_back(pfd);
        }
    }

    _pollFds = newPollFds;
}


bool Server::isCgiInputFd(int fd) const {
    return _cgiInFdToClient.find(fd) != _cgiInFdToClient.end();
}

void Server::handleCgiInput(int cgiInFd) {
    std::map<int, int>::iterator it = _cgiInFdToClient.find(cgiInFd);
    if (it == _cgiInFdToClient.end())
        return;

    std::map<int, Client>::iterator clientIt = _clients.find(it->second);
    if (clientIt == _clients.end())
        return;

    Client& client = clientIt->second;
    if (client.getState() == CGI_RUNNING && client.getCgi()) {
        client.updateActivity();
        client.getCgi()->writeBodyChunk();
    }
}


bool Server::isCgiFd(int fd) const {
    return _cgiFdToClient.find(fd) != _cgiFdToClient.end();
}

void Server::handleCgiOutput(int cgiFd) {
    std::map<int, int>::iterator it = _cgiFdToClient.find(cgiFd);
    if (it == _cgiFdToClient.end())
        return;

    int clientFd = it->second;
    std::map<int, Client>::iterator clientIt = _clients.find(clientFd);
    if (clientIt == _clients.end())
        return;

    Client& client = clientIt->second;
    if (client.getState() == CGI_RUNNING && client.getCgi()) {
        client.updateActivity();
        client.processCgiRead();
    }
}

void Server::stop() {
    _running = false;
    
    std::map<int, Client>::iterator it;
    for (it = _clients.begin(); it != _clients.end(); ++it) {
        it->second.close();
    }
    _clients.clear();
    
    for (size_t i = 0; i < _listenFds.size(); ++i) {
        ::close(_listenFds[i]);
    }
    _listenFds.clear();
    _pollFds.clear();
    _fdToConfig.clear();
}

/* void Server::acceptConnection(int listenFd) {
    while (true) {
        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);

        int clientFd = accept(listenFd, (struct sockaddr*)&clientAddr, &addrLen);
        if (clientFd == -1)
            break;

        if (_clients.size() >= MAX_CLIENTS) {
            ::close(clientFd);
            continue;
        }

        if (!Utils::setNonBlocking(clientFd)) {
            ::close(clientFd);
            continue;
        }

        std::string clientIp = inet_ntoa(clientAddr.sin_addr);
        int clientPort = ntohs(clientAddr.sin_port);

        Client client(clientFd, clientIp, clientPort);
        client.setServerConfig(_fdToConfig[listenFd]);

        _clients[clientFd] = client;

        struct pollfd pfd;
        pfd.fd = clientFd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        _pollFds.push_back(pfd);
    }
} */
void Server::acceptConnection(int listenFd) {
    while (true) {
        struct sockaddr_in clientAddr;
        socklen_t addrLen = sizeof(clientAddr);

        int clientFd = accept(listenFd, (struct sockaddr*)&clientAddr, &addrLen);
        if (clientFd == -1)
            break;

        if (_clients.size() >= MAX_CLIENTS) {
            ::close(clientFd);
            continue;
        }

        if (!Utils::setNonBlocking(clientFd)) {
            ::close(clientFd);
            continue;
        }

        std::string clientIp = inet_ntoa(clientAddr.sin_addr);
        int clientPort = ntohs(clientAddr.sin_port);

        Client client(clientFd, clientIp, clientPort);
        client.setServerConfig(_fdToConfig[listenFd]);
        _clients[clientFd] = client;
    }
}

void Server::handleClient(int fd, short events) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it == _clients.end())
        return;

    Client& client = it->second;

    if (events & (POLLERR | POLLNVAL)) {
        removeClient(fd);
        return;
    }

    if (client.getState() == READING_REQUEST && (events & POLLIN)) {
        if (!client.readData()) {
            removeClient(fd);
            return;
        }
    }

    if (client.getState() == WRITING_RESPONSE && (events & POLLOUT)) {
        if (!client.writeData()) {
            removeClient(fd);
            return;
        }
    }

    if ((events & POLLHUP) && client.getState() != WRITING_RESPONSE) {
        removeClient(fd);
        return;
    }

    if (client.getState() == CLOSED) {
        removeClient(fd);
    }
}

void Server::removeClient(int fd) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it != _clients.end()) {
        it->second.close();
        _clients.erase(it);
    }
}

void Server::checkTimeouts() {
    std::vector<int> toRemove;

    std::map<int, Client>::iterator it;
    for (it = _clients.begin(); it != _clients.end(); ++it) {
        Client& client = it->second;

        if (client.getState() == CGI_RUNNING && client.getCgi()) {
            if (client.getCgi()->checkTimeout()) {
                client.handleCgiTimeout();
            }
            continue;
        }

        if (client.getState() == WRITING_RESPONSE) {
            if (client.isTimedOut(TIMEOUT_SEC)) {
                toRemove.push_back(it->first);
            }
            continue;
        }

        if (client.isTimedOut(TIMEOUT_SEC)) {
            toRemove.push_back(it->first);
        }
    }

    for (size_t i = 0; i < toRemove.size(); ++i) {
        removeClient(toRemove[i]);
    }
}

const ServerConfig* Server::findServerForRequest(int listenFd, const std::string& host) {
    std::map<int, const ServerConfig*>::iterator it = _fdToConfig.find(listenFd);
    if (it == _fdToConfig.end())
        return NULL;
    
    int port = it->second->getPort();
    return _config.findServer(host, port);
}

bool Server::isListenFd(int fd) const {
    for (size_t i = 0; i < _listenFds.size(); ++i) {
        if (_listenFds[i] == fd)
            return true;
    }
    return false;
}