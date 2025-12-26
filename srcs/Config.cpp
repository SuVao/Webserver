
#include "Config.hpp"

//void Config::parse(const std::string& path)
//{
//	// av[1]
//	
//}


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

static std::string trim(const std::string &str)
{
	size_t start = str.find_first_not_of(" \t");
	size_t end = str.find_last_not_of(" \t;");
	if (start == std::string::npos)
		return "";
	return str.substr(start, end - start + 1);
}


void Config::parseLine(const std::string &line, ServerConfig &server)
{
	std::istringstream iss(line);
	std::string key;
	std::string value;

	iss >> key;
	std::getline(iss, value);
	value = trim(value);

	if (key == "listen")
		server.port = toInt(value);
	else if (key == "host")
		server.host = value;
	else if (key == "root")
		server.root = value;
	else if (key == "index")
		server.index = value;
}


Config::Config(char *av)
{
	std::ifstream file(av);
	if (!file)
		throw std::runtime_error("Error opening config file");

	std::string line;
	ServerConfig server;

	while (std::getline(file, line))
	{
		line = trim(line);
		if (line.empty() || line[0] == '#')
			continue;

		parseLine(line, server);
	}
	std::cout << server.host << " | " << server.index << " | " << server.port << " | " << server.root << '\n';
	_servers.push_back(server);
}

const ServerConfig& Config::getServers(int index) const
{
	if (index < 0)
		throw std::runtime_error("Bad index servers\n");
	return _servers[index];
}