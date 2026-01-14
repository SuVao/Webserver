#include "Config.hpp"
#include <algorithm>

int toInt(const std::string& s) 
{
	std::istringstream iss(s);
	int res;
	iss >> res;
	return res;
}

static std::string trim(const std::string &str) 
{
	size_t start = str.find_first_not_of(" \t\r\n");
	size_t end = str.find_last_not_of(" \t\r\n;{}");
	if (start == std::string::npos) 
		return "";
	return str.substr(start, end - start + 1);
}

std::vector<std::string> splitMethods(const std::string& s)
{
	std::vector<std::string> methods;
	std::istringstream iss(s);
	std::string m;
	while (iss >> m) methods.push_back(m);
		return methods;
}

Config::Config(char *av)
{
	std::ifstream file(av);

	if (!file.is_open())
		throw std::runtime_error("Failed to ope ther");

	std::string line;
	ServerConfig* currentServer = NULL;
	Location* currentLoc = NULL;
	bool inLocation = false;	
	
	while (std::getline(file, line)) 
	{
		std::string trimmed = trim(line);
		if (trimmed.empty() || trimmed[0] == '#') 
			continue;
		if (trimmed == "server") 
		{
			_servers.push_back(ServerConfig());
			currentServer = &_servers.back();
			currentServer->port = 80; 
			continue;
		}	
		if (!currentServer)
			continue;
		if (line.find("location") != std::string::npos)
		{
			Location loc;
			std::istringstream iss(trimmed);
			std::string cmd, path;
			iss >> cmd >> path;
			loc.path = path;

			currentServer->locations.push_back(loc);
			currentLoc = &currentServer->locations.back();
			inLocation = true;
			continue;
		}	
		if (trimmed == "}") 
		{
			inLocation = false;
			currentLoc = NULL;
			continue;
		}	
		std::istringstream iss(trimmed);
		std::string key, value;
		iss >> key;
		std::getline(iss, value);
		value = trim(value);	
		if (inLocation && currentLoc) 
		{
			if (key == "root")
				currentLoc->root = value;
			else if (key == "index")
				currentLoc->index = value;
			else if (key == "methods")
				currentLoc->methods = splitMethods(value);
			else if (key == "cgi_pass")
				currentLoc->cgi_pass = value;
		}
		else 
		{
			if (key == "listen") 
				currentServer->port = toInt(value);
			else if (key == "host")
				currentServer->host = value;
			else if (key == "root") 
				currentServer->root = value;
			else if (key == "index")
				currentServer->index = value;
		}
	}
}

Location* findLocation(ServerConfig& server, std::string requestPath)
{
	Location* bestMatch = NULL;

	for (size_t i = 0; i < server.locations.size(); ++i)
	{
		// Verifica se o path da requisição começa com o path da location
		// Ex: request "/cgi-bin/test.py" começa com location "/cgi-bin"
		if (requestPath.find(server.locations[i].path) == 0) 
		{
			// Guardamos a que tiver o path mais longo (match mais específico)
			if (!bestMatch || server.locations[i].path.length() > bestMatch->path.length()) 
				bestMatch = &server.locations[i];
			
		}
	}
	return bestMatch;
}

const ServerConfig& Config::getServers(int index) const 
{
	if (index < 0 || static_cast<size_t>(index) >= _servers.size())
		throw std::runtime_error("Index de servidor inválido");
	return _servers[index];
}