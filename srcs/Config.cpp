#include "Config.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

/**
 * @brief Converte uma string para inteiro.
 * @param s String contendo o número.
 * @return O valor inteiro convertido.
 */
static int toInt(const std::string& s) 
{
	std::istringstream iss(s);
	int res;
	iss >> res;
	return res;
}

/**
 * @brief Remove espaços em branco e caracteres de formatação/sintaxe 
 * das extremidades de uma string.
 * @param str A string original.
 * @return Uma nova string limpa.
 */
static std::string trim(const std::string &str) 
{
	size_t start = str.find_first_not_of(" \t\r\n");
	size_t end = str.find_last_not_of(" \t\r\n;{}");
	
	if (start == std::string::npos) 
		return "";
	return str.substr(start, end - start + 1);
}

/**
 * @brief Divide uma string de métodos HTTP (ex: "GET POST") num vetor.
 * @param s String com os métodos separados por espaços.
 */
static std::vector<std::string> splitMethods(const std::string& s)
{
	std::vector<std::string> methods;
	std::istringstream iss(s);
	std::string m;
	while (iss >> m) 
		methods.push_back(m);
	return methods;
}

/**
 * @brief Construtor da classe Config. 
 * Realiza o parsing do arquivo de configuração linha a linha.
 */
Config::Config(char *av)
{
	std::ifstream file(av);
	if (!file.is_open())
		throw std::runtime_error("Erro: Não foi possível abrir o arquivo de configuração.");

	std::string line;
	ServerConfig* currentServer = NULL;
	Location* currentLoc = NULL;
	bool inLocation = false;
	bool inServer = false;

	while (std::getline(file, line))
	{
		std::string trimmed = trim(line);

		if (trimmed.empty() || trimmed[0] == '#')
			continue;

		// Start server
		if (trimmed == "server")
		{
			_servers.push_back(ServerConfig());
			currentServer = &_servers.back();
			currentServer->port = 80;
			currentServer->client_max_body_size = 1048576;
			inServer = true;
			inLocation = false;
			currentLoc = NULL;
			continue;
		}

		if (!inServer || !currentServer)
			continue;

		// Start location
		if (trimmed.find("location") == 0)
		{
			Location loc;
            loc.cgi_by_ext.clear();
            loc.redirect_code = 0;
            loc.redirect_url = "";
			loc.cgi = false;
			loc.autoindex = false;

			std::istringstream iss(trimmed);
			std::string cmd, path;
			iss >> cmd >> path;
			loc.path = path;

			currentServer->locations.push_back(loc);
			currentLoc = &currentServer->locations.back();
			inLocation = true;
			continue;
		}

		// End block
		if (trimmed == "}")
		{
			if (inLocation)
			{
				inLocation = false;
				currentLoc = NULL;
			}
			else
			{
				// end server
				inServer = false;
				currentServer = NULL;
				currentLoc = NULL;
			}
			continue;
		}

		// Key-Value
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
            {
                // Novo formato: cgi_pass .ext /path/to/handler
                // Ex: cgi_pass .py /usr/bin/python3
                // Ex: cgi_pass .bla ./www/cgi-bin/cgi_test
                std::istringstream cgi(value);
                std::string ext, pass;
                cgi >> ext >> pass;

                if (!ext.empty() && ext[0] == '.' && !pass.empty())
                {
                    currentLoc->cgi_by_ext[ext] = pass;
                    currentLoc->cgi = true;
                }
                else
                {
                    // fallback antigo: cgi_pass /usr/bin/python3
                    currentLoc->cgi_pass = value;
                    currentLoc->cgi = true;
                }
            }
			else if (key == "upload_dir")
				currentLoc->upload_dir = value;
			else if (key == "autoindex")
				currentLoc->autoindex = (value == "on");
            else if (key == "redirect" || key == "return")
            {
                std::istringstream r(value);
                int code;
                std::string url;
                r >> code >> url;
                currentLoc->redirect_code = code;
                currentLoc->redirect_url = url;
            }
		}
		else
		{
			if (key == "listen")
				currentServer->port = toInt(value);
			else if (key == "host")
				currentServer->host = value;
			else if (key == "server_name")
				currentServer->server_name = value;
			else if (key == "root")
				currentServer->root = value;
			else if (key == "index")
				currentServer->index = value;
			else if (key == "client_max_body_size")
				currentServer->client_max_body_size = toInt(value);
			else if (key == "error_page")
			{
				std::istringstream ep(value);
				int code;
				std::string path;
				ep >> code >> path;
				currentServer->error_pages[code] = path;
			}
		}
	}

	file.close();
}


/**
 * @brief Encontra a localização que melhor corresponde ao URI da requisição.
 * Utiliza o algoritmo de "Longest Prefix Match".
 */
Location* Config::findLocation(ServerConfig& server, std::string requestPath)
{
	Location* bestMatch = NULL;

	for (size_t i = 0; i < server.locations.size(); ++i)
	{
		if (requestPath.find(server.locations[i].path) == 0) 
		{
			if (!bestMatch || server.locations[i].path.length() > bestMatch->path.length()) 
			{
				bestMatch = &server.locations[i];
			}
		}
	}
	return bestMatch;
}

/**
 * @brief Getter seguro para um servidor específico.
 */
const ServerConfig& Config::getServers(int index) const 
{
	if (index < 0 || static_cast<size_t>(index) >= _servers.size())
		throw std::runtime_error("Index de servidor inválido");
	return _servers[index];
}

size_t Config::getServerCount() const
{
	return _servers.size();
}