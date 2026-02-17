#include "Webserv.hpp"
#include <algorithm>
#include <cstring>
#include <ctime>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <unistd.h>
#include <fcntl.h>
#include <signal.h>

#include <fstream>
#include <sstream>
#include <iostream>
#include <limits.h>
#include <stdlib.h>

int g_stop = 1;
static void handling(int sig) { (void)sig; g_stop = 0; }

static std::string getExt(const std::string& path)
{
	size_t dot = path.rfind('.');
	if (dot == std::string::npos)
		return "";
	return path.substr(dot);
}

static std::string makeHeadResponseForceCL0(const std::string& resp)
{
    size_t header_end = resp.find("\r\n\r\n");
    if (header_end == std::string::npos)
        return resp;

    std::string headers = resp.substr(0, header_end);

    // Remove qualquer Content-Length existente
    while (true)
    {
        size_t pos = headers.find("\r\nContent-Length:");
        if (pos == std::string::npos)
            break;
        size_t line_end = headers.find("\r\n", pos + 2);
        if (line_end == std::string::npos)
        {
            headers.erase(pos);
            break;
        }
        headers.erase(pos, line_end - pos);
    }

    // Adiciona Content-Length: 0 (no fim dos headers)
    headers += "\r\nContent-Length: 0";

    return headers + "\r\n\r\n";
}

static bool splitCgiUri(const std::string& uri, const std::string& locPath,
						std::string& scriptName, std::string& pathInfo)
{
	// uri:     /cgi-bin/cgi_tester/cgi-bin/cgi_tester
	// locPath: /cgi-bin
	// scriptName: cgi_tester
	// pathInfo:   /cgi-bin/cgi_tester

	if (uri.find(locPath) != 0)
		return false;

	std::string rest = uri.substr(locPath.size()); // "/cgi_tester/cgi-bin/cgi_tester"
	if (!rest.empty() && rest[0] == '/')
		rest.erase(0, 1); // "cgi_tester/cgi-bin/cgi_tester"

	if (rest.empty())
		return false; // não há script

	size_t slash = rest.find('/');
	if (slash == std::string::npos)
	{
		scriptName = rest;   // "cgi_tester"
		pathInfo = "";       // vazio
	}
	else
	{
		scriptName = rest.substr(0, slash);          // "cgi_tester"
		pathInfo = "/" + rest.substr(slash + 1);     // "/cgi-bin/cgi_tester"
	}
	return !scriptName.empty();
}

/* ===== multipart helpers (upload) ===== */

static std::string trimSpaces(const std::string& s)
{
	size_t a = s.find_first_not_of(" \t\r\n");
	size_t b = s.find_last_not_of(" \t\r\n");
	if (a == std::string::npos) return "";
	return s.substr(a, b - a + 1);
}

static std::string basenameOnly(std::string name)
{
	for (size_t i = 0; i < name.size(); ++i)
		if (name[i] == '\\') name[i] = '/';
	size_t p = name.rfind('/');
	if (p != std::string::npos) name = name.substr(p + 1);
	return name;
}

static std::string sanitizeFilename(const std::string& in)
{
	std::string s = basenameOnly(in);
	std::string out;
	for (size_t i = 0; i < s.size(); ++i)
	{
		char c = s[i];
		if ((c >= 'a' && c <= 'z') ||
			(c >= 'A' && c <= 'Z') ||
			(c >= '0' && c <= '9') ||
			c == '.' || c == '_' || c == '-')
			out += c;
	}
	if (out.empty() || out == "." || out == "..")
		out = "upload.bin";
	return out;
}

static std::string getBoundaryFromContentType(const std::string& ct)
{
	std::string key = "boundary=";
	size_t pos = ct.find(key);
	if (pos == std::string::npos) return "";
	std::string b = trimSpaces(ct.substr(pos + key.size()));
	if (b.size() >= 2 && b[0] == '"' && b[b.size()-1] == '"')
		b = b.substr(1, b.size()-2);
	return b;
}

struct MultipartFile { std::string filename; std::string data; };

static bool parseMultipartFindFile(const std::string& body, const std::string& boundary, MultipartFile& out)
{
	std::string delim = "--" + boundary;
	size_t pos = 0;

	while (true)
	{
		size_t part = body.find(delim, pos);
		if (part == std::string::npos) return false;

		if (body.compare(part, delim.size() + 2, delim + "--") == 0)
			return false;

		size_t lineEnd = body.find("\r\n", part);
		if (lineEnd == std::string::npos) return false;

		size_t headersStart = lineEnd + 2;
		size_t headersEnd = body.find("\r\n\r\n", headersStart);
		if (headersEnd == std::string::npos) return false;

		std::string headers = body.substr(headersStart, headersEnd - headersStart);

		size_t dataStart = headersEnd + 4;
		size_t dataEnd = body.find("\r\n" + delim, dataStart);
		if (dataEnd == std::string::npos) return false;

		size_t fn = headers.find("filename=");
		if (fn != std::string::npos)
		{
			std::string filename;
			size_t q1 = headers.find('"', fn);
			size_t q2 = (q1 != std::string::npos) ? headers.find('"', q1 + 1) : std::string::npos;
			if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1 + 1)
				filename = headers.substr(q1 + 1, q2 - q1 - 1);

			out.filename = sanitizeFilename(filename);
			out.data = body.substr(dataStart, dataEnd - dataStart);
			return true;
		}

		pos = dataEnd;
	}
}

static std::string uploadDirToUrlPrefix(std::string d)
{
	// "./www/uploads/tmp" => "/uploads/tmp"
	if (d.size() >= 2 && d[0] == '.' && d[1] == '/')
		d = d.substr(1);
	if (d.find("/www/") == 0)
		d = d.substr(4);
	if (d.empty() || d[0] != '/')
		d = "/" + d;
	return d;
}

/* ===== Webserv ===== */

Webserv::Webserv(char *av) : _config(av), _stop(false), _activeClient(NULL), _activeConfig(NULL) {}
Webserv::~Webserv() { cleanUp(); }

void Webserv::setNonBlocking(int fd)
{
	int flags = fcntl(fd, F_GETFL, 0);
	if (flags != -1) fcntl(fd, F_SETFL, flags | O_NONBLOCK);

	int fdflags = fcntl(fd, F_GETFD, 0);
	if (fdflags != -1) fcntl(fd, F_SETFD, fdflags | FD_CLOEXEC);
}

int Webserv::createSocket(const ServerConfig &cfg)
{
	int fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd < 0) throw std::runtime_error("socket failed");

	int opt = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(cfg.port);
	addr.sin_addr.s_addr = cfg.host.empty() ? INADDR_ANY : inet_addr(cfg.host.c_str());

	if (bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0)
	{
		close(fd);
		throw std::runtime_error("bind failed");
	}
	return fd;
}

void Webserv::init()
{
	// one listener per host:port, but allow multiple server blocks share it
	std::map<std::string, int> listeners;

	for (size_t i = 0; i < _config.getServerCount(); ++i)
	{
		const ServerConfig& cfg = _config.getServers((int)i);
		std::ostringstream key;
		key << cfg.host << ":" << cfg.port;
		std::string k = key.str();

		int fd;
		if (listeners.find(k) == listeners.end())
		{
			fd = createSocket(cfg);
			setNonBlocking(fd);
			if (listen(fd, SOMAXCONN) < 0)
			{
				close(fd);
				throw std::runtime_error("listen failed");
			}
			listeners[k] = fd;
			std::cout << "Listener: " << k << " fd=" << fd << "\n";
		}
		else
			fd = listeners[k];

		_servers.push_back(Server(cfg, fd));
	}
}

std::string Webserv::extractHost(const std::string& hostHeader)
{
	// "example.com:8080" => "example.com"
	size_t p = hostHeader.find(':');
	if (p == std::string::npos) return hostHeader;
	return hostHeader.substr(0, p);
}

const ServerConfig& Webserv::selectConfigForClient(int listener_fd, const Request* req) const
{
	// default first that matches fd
	size_t first = 0;
	bool foundFirst = false;

	std::string host = "";
	if (req) host = extractHost(req->getHeader("Host"));

	for (size_t i = 0; i < _servers.size(); ++i)
	{
		if (_servers[i].getFd() != listener_fd) continue;
		if (!foundFirst) { first = i; foundFirst = true; }

		const ServerConfig& cfg = _servers[i].getConfig();
		if (!cfg.server_name.empty() && cfg.server_name == host)
			return cfg;
	}
	return _servers[first].getConfig();
}

std::string Webserv::buildRedirectResponse(int code, const std::string& url)
{
	std::ostringstream oss;
	oss << "HTTP/1.1 " << code << " " << getStatusText(code) << "\r\n";
	oss << "Location: " << url << "\r\n";
	oss << "Content-Length: 0\r\n";
	oss << "Connection: close\r\n\r\n";
	return oss.str();
}

void Webserv::parseCgiOutput(const std::string& out, int &status, std::string &ct, std::string &body)
{
	status = 200;
	ct = "text/html";
	body = out;

	size_t header_end = out.find("\r\n\r\n");
	size_t skip = 4;
	if (header_end == std::string::npos)
	{
		header_end = out.find("\n\n");
		skip = 2;
	}
	if (header_end == std::string::npos) return;

	std::string headers = out.substr(0, header_end);
	body = out.substr(header_end + skip);

	size_t st = headers.find("Status:");
	if (st == std::string::npos) st = headers.find("status:");
	if (st != std::string::npos)
	{
		size_t p = headers.find_first_not_of(" \t", st + 7);
		if (p != std::string::npos) status = std::atoi(headers.c_str() + p);
		if (status <= 0) status = 200;
	}

	size_t ctp = headers.find("Content-Type:");
	if (ctp == std::string::npos) ctp = headers.find("content-type:");
	if (ctp != std::string::npos)
	{
		size_t p = ctp + 13;
		size_t e = headers.find('\n', p);
		if (e == std::string::npos) e = headers.size();
		ct = trimSpaces(headers.substr(p, e - p));
		if (!ct.empty() && ct[ct.size()-1] == '\r')
			ct.erase(ct.size()-1);
	}
}

void Webserv::handleCgiFinish(Client* c)
{
	int status; std::string ct; std::string body;
	parseCgiOutput(c->cgiOutput(), status, ct, body);
	c->stopCGI();
	c->setResponse(buildResponse(status, body, ct));
}

void Webserv::run()
{
	init();

	signal(SIGINT, handling);
	signal(SIGPIPE, SIG_IGN);

	while (g_stop && !_stop)
	{
		fd_set read_fds;
		fd_set write_fds;
		FD_ZERO(&read_fds);
		FD_ZERO(&write_fds);

		int max_fd = 0;

		// 1) Listeners: sempre em READ
		for (size_t s = 0; s < _servers.size(); ++s)
		{
			int lfd = _servers[s].getFd();
			FD_SET(lfd, &read_fds);
			if (lfd > max_fd) max_fd = lfd;
		}

		// 2) Clientes + CGI pipes
		for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
		{
			Client* c = it->second;
			int cfd = c->getFd();

			if (c->getState() == STATE_READING)
				FD_SET(cfd, &read_fds);
			else if (c->getState() == STATE_WRITING)
				FD_SET(cfd, &write_fds);

			if (cfd > max_fd) max_fd = cfd;

			if (c->getState() == STATE_CGI)
			{
				int rfd = c->cgiReadFd();
				int wfd = c->cgiWriteFd();

				if (rfd >= 0)
				{
					FD_SET(rfd, &read_fds);
					if (rfd > max_fd) max_fd = rfd;
				}
				if (c->cgiHasWrite() && wfd >= 0)
				{
					FD_SET(wfd, &write_fds);
					if (wfd > max_fd) max_fd = wfd;
				}
			}
		}

		struct timeval timeout;
		timeout.tv_sec = 1;
		timeout.tv_usec = 0;

		int activity = select(max_fd + 1, &read_fds, &write_fds, NULL, &timeout);
		if (activity <= 0)
			continue;

		// 3) Accept: no máximo 1 accept por listener por iteração
		for (size_t s = 0; s < _servers.size(); ++s)
		{
			int lfd = _servers[s].getFd();
			if (FD_ISSET(lfd, &read_fds))
			{
				int client_fd = accept(lfd, NULL, NULL);
				if (client_fd >= 0)
				{
					setNonBlocking(client_fd);
					_clients[client_fd] = new Client(client_fd, lfd);
				}
			}
		}

		// 4) Processar clientes (1 operação por iteração)
		for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); )
		{
			Client* c = it->second;
			int cfd = it->first;
			bool close_now = false;
			time_t now = std::time(NULL);

			// timeout simples para requests incompletos
			if (c->getState() == STATE_READING && (now - c->lastActivity()) > 30)
				close_now = true;

			// ---- READING ----
			if (!close_now && c->getState() == STATE_READING && FD_ISSET(cfd, &read_fds))
			{
				if (!c->receiveOnce())
				{
					close_now = true;
				}
				else if (c->requestComplete())
				{
					c->parseRequest();

					// escolher config associada ao listener do cliente
					const ServerConfig* cfg = NULL;
					for (size_t s = 0; s < _servers.size(); ++s)
					{
						if (_servers[s].getFd() == c->getListenerFd())
						{
							cfg = &_servers[s].getConfig();
							break;
						}
					}
					if (!cfg && !_servers.empty())
						cfg = &_servers[0].getConfig();

					_activeClient = c;
					_activeConfig = cfg;

					std::string resp = handleRequest(c->getRequest(), *cfg);

					_activeClient = NULL;
					_activeConfig = NULL;

					// Se for CGI, handleRequest pode devolver "" (response virá depois)
					if (!resp.empty() && c->getState() != STATE_CGI)
						c->setResponse(resp);
				}
			}
			// ---- WRITING ----
			else if (!close_now && c->getState() == STATE_WRITING && FD_ISSET(cfd, &write_fds))
			{
				if (!c->sendOnce())
					close_now = true;
				else if (c->getState() == STATE_DONE)
					close_now = true;
			}
			// ---- CGI ----
			else if (!close_now && c->getState() == STATE_CGI)
			{
				// timeout CGI
				if (c->cgiTimedOut(now, 10))
				{
					// devolve 504
					const ServerConfig* cfg = NULL;
					for (size_t s = 0; s < _servers.size(); ++s)
					{
						if (_servers[s].getFd() == c->getListenerFd())
						{
							cfg = &_servers[s].getConfig();
							break;
						}
					}
					if (!cfg && !_servers.empty())
						cfg = &_servers[0].getConfig();

					c->stopCGI();
					c->setResponse(getErrorPage(504, *cfg));
				}
				else
				{
					// 1 operação: preferir escrever stdin se houver body para enviar
					if (c->cgiHasWrite() && c->cgiWriteFd() >= 0 && FD_ISSET(c->cgiWriteFd(), &write_fds))
					{
						if (!c->cgiWriteOnce())
							close_now = true;
					}
					else if (c->cgiReadFd() >= 0 && FD_ISSET(c->cgiReadFd(), &read_fds))
					{
						if (!c->cgiReadOnce())
							close_now = true;
					}

					// verificar saída do processo
					c->cgiPollExitOnce();

					// terminou -> construir resposta
					if (!close_now && c->cgiDone())
					{
						int status = 200;
						std::string ct = "text/html";
						std::string body;

						parseCgiOutput(c->cgiOutput(), status, ct, body);

						c->stopCGI();
						c->setResponse(buildResponse(status, body, ct));
					}
				}
			}

			if (close_now)
			{
				int fd_to_close = cfd;
				++it;
				delete _clients[fd_to_close];
				_clients.erase(fd_to_close);
				close(fd_to_close);
				continue;
			}

			++it;
		}
	}

	cleanUp();
}

/* ====== request handling (mostly your original) ====== */

std::string Webserv::handleRequest(Request* req, const ServerConfig& config)
{
    if (!req || !req->isValid())
        return buildResponse(400, "<h1>400 Bad Request</h1>", "text/html");

    std::string method = req->getMethod();
    bool is_head = (method == "HEAD");

    // suporta (ajusta se tiveres PUT)
    if (method != "GET" && method != "POST" && method != "DELETE" && method != "HEAD")
    {
        std::string r = buildResponse(501, "<h1>501 Not Implemented</h1>", "text/html");
        return is_head ? makeHeadResponseForceCL0(r) : r;
    }

    if (req->getBody().size() > config.client_max_body_size)
    {
        std::string r = buildResponse(413, "<h1>413 Payload Too Large</h1>", "text/html");
        return is_head ? makeHeadResponseForceCL0(r) : r;
    }

    Location* loc = _config.findLocation(const_cast<ServerConfig&>(config), req->getPath());
    if (!loc)
    {
        std::string r = getErrorPage(404, config);
        return is_head ? makeHeadResponseForceCL0(r) : r;
    }

    // check allowed methods: HEAD é HEAD (não é GET)
    if (!loc->methods.empty())
    {
        bool allowed = false;
        for (size_t i = 0; i < loc->methods.size(); ++i)
        {
            if (loc->methods[i] == method)
            {
                allowed = true;
                break;
            }
        }
        if (!allowed)
        {
            std::string r = buildResponse(405, "<h1>405 Method Not Allowed</h1>", "text/html");
            return is_head ? makeHeadResponseForceCL0(r) : r;
        }
    }

    std::string resp;

    if (method == "GET")
        resp = handleGET(req, loc, config);
    else if (method == "HEAD")
    {
        // HEAD permitido: comporta-se como GET mas sem body
        std::string getResp = handleGET(req, loc, config);
        resp = makeHeadResponseForceCL0(getResp);
        return resp;
    }
    else if (method == "POST")
        resp = handlePOST(req, loc, config);
    else // DELETE
        resp = handleDELETE(req, loc);

    return resp;
}

std::string Webserv::handleGET(Request* req, Location* loc, const ServerConfig& config)
{
	std::string uri = req->getPath();
	std::string root = loc->root.empty() ? config.root : loc->root;

	// Mapeamento normal URI -> filesystem path
	std::string filepath;
	if (loc->path == "/")
		filepath = root + uri;
	else
		filepath = root + uri.substr(loc->path.length());

	// Diretórios
	if (isDirectory(filepath))
	{
		std::string index_file = loc->index.empty() ? config.index : loc->index;
		if (!index_file.empty())
		{
			std::string index_path = filepath;
			if (!index_path.empty() && index_path[index_path.size() - 1] != '/')
				index_path += "/";
			index_path += index_file;

			if (fileExists(index_path))
				return serveFile(index_path);
		}

		if (loc->autoindex)
			return listDirectory(filepath, uri);

		// tester: diretório sem index e sem autoindex => 404
		return getErrorPage(404, config);
	}

	// CGI por extensão (config-driven)
	if (loc->cgi)
	{
		// Para permitir PATH_INFO (ex: /cgi-bin/script/extra), isolamos o script
		std::string scriptFsPath = filepath;

		std::string scriptName, pathInfo;
		if (splitCgiUri(uri, loc->path, scriptName, pathInfo))
		{
			// scriptFsPath = root + "/" + scriptName
			scriptFsPath = root;
			if (!scriptFsPath.empty() && scriptFsPath[scriptFsPath.size() - 1] != '/')
				scriptFsPath += "/";
			scriptFsPath += scriptName;
		}

		std::string ext = getExt(scriptFsPath);

		// 1) regra por extensão
		std::map<std::string, std::string>::iterator it = loc->cgi_by_ext.find(ext);
		if (it != loc->cgi_by_ext.end())
		{
			if (ext == ".bla")
			{
				// Para .bla: o CGI script é o handler (cgi_test) e o PATH_INFO será o URI pedido
				return executeCGI(req, it->second, ""); // exec direto do cgi_test (interpreter vazio)
			}
			return executeCGI(req, scriptFsPath, it->second); // .py etc continuam como interpreter normal
		}

		// 2) fallback antigo (se ainda quiseres suportar cgi_pass sem ext)
		if (!loc->cgi_pass.empty())
			return executeCGI(req, scriptFsPath, loc->cgi_pass);

		// 3) fallback: se for executável ELF, exec direto
		if (access(scriptFsPath.c_str(), X_OK) == 0)
			return executeCGI(req, scriptFsPath, "");
	}

	// ficheiro estático normal
	return serveFile(filepath);
}

std::string Webserv::handlePOST(Request* req, Location* loc, const ServerConfig& config)
{
	std::string uri = req->getPath();
	std::string root = loc->root.empty() ? config.root : loc->root;

	std::string filepath;
	if (loc->path == "/")
		filepath = root + uri;
	else
		filepath = root + uri.substr(loc->path.length());

	// CGI por extensão (config-driven)
	if (loc->cgi)
	{
		// Para permitir PATH_INFO (ex: /cgi-bin/script/extra), isolamos o script
		std::string scriptFsPath = filepath;

		std::string scriptName, pathInfo;
		if (splitCgiUri(uri, loc->path, scriptName, pathInfo))
		{
			scriptFsPath = root;
			if (!scriptFsPath.empty() && scriptFsPath[scriptFsPath.size() - 1] != '/')
				scriptFsPath += "/";
			scriptFsPath += scriptName;
		}

		std::string ext = getExt(scriptFsPath);

		// 1) regra por extensão (ex: .bla -> ./www/cgi-bin/cgi_test)
		std::map<std::string, std::string>::iterator it = loc->cgi_by_ext.find(ext);
		if (it != loc->cgi_by_ext.end())
			return executeCGI(req, scriptFsPath, it->second);

		// 2) fallback antigo (se ainda suportares)
		if (!loc->cgi_pass.empty())
			return executeCGI(req, scriptFsPath, loc->cgi_pass);

		// 3) fallback: exec direto se for executável ELF
		if (access(scriptFsPath.c_str(), X_OK) == 0)
			return executeCGI(req, scriptFsPath, "");
	}

	// Upload (se permitido)
	if (!loc->upload_dir.empty())
		return saveUpload(req, loc->upload_dir);

	return buildResponse(200, "<h1>POST received</h1>", "text/html");
}

std::string Webserv::handleDELETE(Request* req, Location* loc)
{
	// use active config for root fallback/error pages
	if (!_activeConfig)
		return buildResponse(500, "<h1>500 Internal Server Error</h1>", "text/html");

	const ServerConfig& config = *_activeConfig;

	std::string uri = req->getPath();
	std::string root = loc->root.empty() ? config.root : loc->root;

	std::string filepath;
	if (loc->path == "/") filepath = root + uri;
	else filepath = root + uri.substr(loc->path.length());

	if (!fileExists(filepath))
		return getErrorPage(404, config);
	if (isDirectory(filepath))
		return getErrorPage(403, config);
	if (deleteFile(filepath))
		return buildResponse(200, "<h1>Deleted</h1>", "text/html");
	return getErrorPage(500, config);
}

std::string Webserv::serveFile(const std::string& filepath)
{
	if (!fileExists(filepath))
		return buildResponse(404, "<h1>404 Not Found</h1>", "text/html");

	std::ifstream file(filepath.c_str(), std::ios::binary);
	if (!file.is_open())
		return buildResponse(403, "<h1>403 Forbidden</h1>", "text/html");

	std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	return buildResponse(200, content, getContentType(filepath));
}

std::string Webserv::listDirectory(const std::string& dirpath, const std::string& uri)
{
	DIR* dir = opendir(dirpath.c_str());
	if (!dir)
		return buildResponse(403, "<h1>403 Forbidden</h1>", "text/html");

	std::string html = "<!DOCTYPE html><html><head><title>Index of " + uri + "</title></head><body>";
	html += "<h1>Index of " + uri + "</h1><hr><ul>";

	struct dirent* entry;
	while ((entry = readdir(dir)) != NULL)
	{
		std::string name = entry->d_name;
		if (name == ".") continue;

		std::string link = uri;
		if (!link.empty() && link[link.size()-1] != '/') link += "/";
		link += name;

		html += "<li><a href=\"" + link + "\">" + name + "</a></li>";
	}

	closedir(dir);
	html += "</ul><hr></body></html>";
	return buildResponse(200, html, "text/html");
}

std::string Webserv::saveUpload(Request* req, const std::string& upload_dir)
{
	std::string ct = req->getHeader("Content-Type");
	std::string filename;
	std::string filedata;

	if (ct.find("multipart/form-data") != std::string::npos)
	{
		std::string boundary = getBoundaryFromContentType(ct);
		if (boundary.empty())
			return buildResponse(400, "<h1>400 Bad Request (missing boundary)</h1>", "text/html");

		MultipartFile mf;
		if (!parseMultipartFindFile(req->getBody(), boundary, mf))
			return buildResponse(400, "<h1>400 Bad Request (multipart parse failed)</h1>", "text/html");

		filename = mf.filename;
		filedata = mf.data;

		if (filename.empty() || filedata.empty())
			return buildResponse(400, "<h1>400 Bad Request (empty file)</h1>", "text/html");
	}
	else
	{
		// text/plain
		filedata = req->getBody();
		if (trimSpaces(filedata).empty())
			return buildResponse(400, "<h1>400 Bad Request (empty text)</h1>", "text/html");

		std::ostringstream oss;
		oss << "text_" << std::time(NULL) << ".txt";
		filename = oss.str();
	}

	std::ostringstream oss;
	oss << "up_" << std::time(NULL) << "_" << filename;
	filename = oss.str();

	std::string filepath = upload_dir + "/" + filename;

	std::ofstream file(filepath.c_str(), std::ios::binary);
	if (!file.is_open())
		return buildResponse(500, "<h1>500 Internal Server Error</h1>", "text/html");

	file.write(filedata.data(), filedata.size());
	file.close();

	std::string url = uploadDirToUrlPrefix(upload_dir) + "/" + filename;
	std::string body = "<h1>Upload OK</h1><p><a href=\"" + url + "\">Open uploaded file</a></p>";
	return buildResponse(201, body, "text/html");
}

bool Webserv::deleteFile(const std::string& filepath)
{
	return (unlink(filepath.c_str()) == 0);
}

std::string Webserv::executeCGI(Request* req, const std::string& script_path,
							   const std::string& interpreter)
{
	if (!_activeClient || !req || !_activeConfig)
		return buildResponse(500, "<h1>500 Internal Server Error</h1>", "text/html");

	if (!fileExists(script_path))
		return getErrorPage(404, *_activeConfig);

	// resolve handler para absoluto (porque CGI::start faz chdir)
	std::string interp = interpreter;
	if (!interp.empty())
	{
		char absbuf[PATH_MAX];
		if (realpath(interp.c_str(), absbuf))
			interp = absbuf;
	}

	if (interp.empty())
	{
		// exec direto: script tem de ser executável
		if (access(script_path.c_str(), X_OK) != 0)
			return getErrorPage(403, *_activeConfig);
	}
	else
	{
		// handler: handler executável, script apenas legível
		if (!fileExists(interp) || access(interp.c_str(), X_OK) != 0)
			return getErrorPage(500, *_activeConfig);

		if (access(script_path.c_str(), R_OK) != 0)
			return getErrorPage(403, *_activeConfig);
	}

	if (!_activeClient->startCGI(script_path, interp))
		return getErrorPage(500, *_activeConfig);

	return "";
}

std::string Webserv::buildResponse(int status_code, const std::string& body,
								   const std::string& content_type)
{
	std::ostringstream oss;
	oss << "HTTP/1.1 " << status_code << " " << getStatusText(status_code) << "\r\n";
	oss << "Content-Type: " << content_type << "\r\n";
	oss << "Content-Length: " << body.length() << "\r\n";
	oss << "Connection: close\r\n\r\n";
	oss << body;
	return oss.str();
}

std::string Webserv::getErrorPage(int status_code, const ServerConfig& config)
{
	std::map<int, std::string>::const_iterator it = config.error_pages.find(status_code);
	if (it != config.error_pages.end() && fileExists(it->second))
	{
		// Lê o ficheiro e devolve com o status correto
		std::ifstream file(it->second.c_str(), std::ios::binary);
		if (file.is_open())
		{
			std::string content((std::istreambuf_iterator<char>(file)),
								std::istreambuf_iterator<char>());
			file.close();
			return buildResponse(status_code, content, getContentType(it->second));
		}
	}

	std::ostringstream oss;
	oss << "<!DOCTYPE html><html><head><title>" << status_code << " "
		<< getStatusText(status_code) << "</title></head><body><h1>"
		<< status_code << " " << getStatusText(status_code)
		<< "</h1></body></html>";

	return buildResponse(status_code, oss.str(), "text/html");
}

std::string Webserv::getStatusText(int code)
{
	switch (code)
	{
		case 200: return "OK";
		case 201: return "Created";
		case 204: return "No Content";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 400: return "Bad Request";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 413: return "Payload Too Large";
		case 500: return "Internal Server Error";
		case 501: return "Not Implemented";
		case 504: return "Gateway Timeout";
		default: return "Unknown";
	}
}

std::string Webserv::getContentType(const std::string& filepath)
{
	size_t dot = filepath.rfind('.');
	if (dot == std::string::npos) return "application/octet-stream";
	std::string ext = filepath.substr(dot);

	if (ext == ".html" || ext == ".htm") return "text/html";
	if (ext == ".txt") return "text/plain; charset=utf-8";
	if (ext == ".css") return "text/css";
	if (ext == ".js") return "application/javascript";
	if (ext == ".json") return "application/json";
	if (ext == ".png") return "image/png";
	if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
	if (ext == ".gif") return "image/gif";
	if (ext == ".pdf") return "application/pdf";
	return "application/octet-stream";
}

bool Webserv::isDirectory(const std::string& path)
{
	struct stat st;
	if (stat(path.c_str(), &st) == 0)
		return S_ISDIR(st.st_mode);
	return false;
}

bool Webserv::fileExists(const std::string& path)
{
	return access(path.c_str(), F_OK) == 0;
}

bool Webserv::getStop() const { return _stop; }
void Webserv::setStop(bool status) { _stop = status; }

void Webserv::cleanUp()
{
	for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		close(it->first);
		delete it->second;
	}
	_clients.clear();

	// close unique listener fds once
	std::map<int, bool> closed;
	for (size_t i = 0; i < _servers.size(); ++i)
	{
		int fd = _servers[i].getFd();
		if (closed.find(fd) == closed.end())
		{
			closed[fd] = true;
			close(fd);
		}
	}
	_servers.clear();
}