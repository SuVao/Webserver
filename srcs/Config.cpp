
#include "Config.hpp"

//void Config::parse(const std::string& path)
//{
//	// av[1]
//	
//}

const std::vector<ServerConfig>& Config::getServers() const
{
	return _servers;
}

int toInt(const std::string& s)
{
	int result = 0;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] < '0' || s[i] > '9')
			break;
		result = result * 10 + (s[i] - '0');
	}
	return result;
}

Config::Config(char *av)
{
	std::ifstream file(av);
	if (!file.is_open())
	{
		std::cerr << "Error in file config\n";
		return ;
	}

	std::string line;
	ServerConfig server;

	while (std::getline(file, line))
	{
		size_t listen = line.find("listen ");
		size_t host = line.find("host ");
		size_t root = line.find("root ");
		if (listen != std::string::npos)
		{
			std::string portStr = line.substr(listen + 7);
			server.port = toInt(portStr);
		}
		if (host != std::string::npos)
		{
			std::string hosts = line.substr(host + 5);
			hosts[hosts.length() - 1] = ' ';
			server.host = hosts;
		}
		if (root != std::string::npos)
		{
			std::string roots = line.substr(root + 5);
			roots[roots.length() - 1] = ' ';
			server.root = roots;
		}
	}
	_servers.push_back(server);
	std::cout << server.port << '\n';
	std::cout << server.root << '\n';
	std::cout << server.host << '\n';

}
