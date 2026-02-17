#pragma once

#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <map>

struct Location
{
	std::string                 path;
	std::vector<std::string>    methods;
	std::string                 root;
	std::string                 index;
	bool                        cgi;
	std::string                 cgi_pass;
	std::string                 upload_dir;
	bool                        autoindex;
	std::map<std::string, std::string> cgi_by_ext; // ".py"->"/usr/bin/python3", ".bla"->"./www/cgi-bin/cgi_test"

	// redirect (opcional no conf)
	int                         redirect_code; // 301/302
	std::string                 redirect_url;
};

struct ServerConfig
{
	int                                 port;
	std::string                         host;
	std::string                         server_name;
	std::string                         root;
	std::string                         index;
	size_t                              client_max_body_size;
	std::map<int, std::string>          error_pages;
	std::vector<Location>               locations;
};

class Config
{
private:
	std::vector<ServerConfig> _servers;

public:
	Config(char *av);
	Location* findLocation(ServerConfig& server, std::string requestPath);

	const ServerConfig& getServers(int index) const;
	size_t getServerCount() const;
};