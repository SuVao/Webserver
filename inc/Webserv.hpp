#pragma once

#include "Server.hpp"
#include "CGI.hpp"
#include "Config.hpp"
#include <csignal>
#include <map>
#include <sys/stat.h>
#include <dirent.h>

class Webserv {
private:
	Config                  _config;
	std::vector<Server>     _servers;
	std::map<int, Client*>  _clients;
	bool                    _stop;

	// helpers para manter assinaturas antigas e ainda assim iniciar CGI
	Client*                 _activeClient;
	const ServerConfig*     _activeConfig;

public:
	Webserv(char *av);
	~Webserv();

	int createSocket(const ServerConfig &cfg);
	void setNonBlocking(int fd);

	void init();
	void run();
	void cleanUp();

	// Request handling
	std::string handleRequest(Request* req, const ServerConfig& config);
	std::string handleGET(Request* req, Location* loc, const ServerConfig& config);
	std::string handlePOST(Request* req, Location* loc, const ServerConfig& config);
	std::string handleDELETE(Request* req, Location* loc);

	// File operations
	std::string serveFile(const std::string& filepath);
	std::string listDirectory(const std::string& dirpath, const std::string& uri);
	std::string saveUpload(Request* req, const std::string& upload_dir);
	bool deleteFile(const std::string& filepath);

	// CGI (agora NÃO bloqueia; apenas inicia e devolve "" enquanto corre)
	std::string executeCGI(Request* req, const std::string& script_path,
						  const std::string& interpreter);

	// Response building
	std::string buildResponse(int status_code, const std::string& body,
							 const std::string& content_type);
	std::string getErrorPage(int status_code, const ServerConfig& config);
	std::string getStatusText(int code);
	std::string getContentType(const std::string& filepath);

	// Utilities
	bool isDirectory(const std::string& path);
	bool fileExists(const std::string& path);

	bool getStop() const;
	void setStop(bool status);

private:
	const ServerConfig& selectConfigForClient(int listener_fd, const Request* req) const;
	static std::string extractHost(const std::string& hostHeader);

	std::string buildRedirectResponse(int code, const std::string& url);

	void handleCgiFinish(Client* c);
	void parseCgiOutput(const std::string& out, int &status, std::string &ct, std::string &body);
};