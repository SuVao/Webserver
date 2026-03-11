#include "Response.hpp"
#include "Utils.hpp"

Response::Response()
    : _statusCode(HTTP_OK)
    , _built(false)
    , _serverConfig(NULL)
    , _location(NULL) {
}

Response::Response(const Response& other) {
    *this = other;
}

Response& Response::operator=(const Response& other) {
    if (this != &other) {
        _statusCode = other._statusCode;
        _statusMessage = other._statusMessage;
        _headers = other._headers;
        _body = other._body;
        _rawResponse = other._rawResponse;
        _built = other._built;
        _serverConfig = other._serverConfig;
        _location = other._location;
    }
    return *this;
}

Response::~Response() {}

void Response::setStatusCode(int code) {
    _statusCode = code;
    setStatusMessage();
}

void Response::setHeader(const std::string& name, const std::string& value) {
    _headers[name] = value;
}

void Response::setBody(const std::string& body) {
    _body = body;
}

void Response::setServerConfig(const ServerConfig* config) {
    _serverConfig = config;
}

void Response::setLocation(const Location* location) {
    _location = location;
}

void Response::setStatusMessage() {
    _statusMessage = getStatusText(_statusCode);
}

std::string Response::getStatusText(int code) {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        default: return "Unknown";
    }
}

void Response::buildResponse() {
    if (_built)
        return;
    
    setStatusMessage();
    
    if (_headers.find("Content-Type") == _headers.end()) {
        _headers["Content-Type"] = "text/html";
    }
    _headers["Content-Length"] = Utils::intToString(_body.size());
    _headers["Date"] = Utils::getCurrentTime();
    _headers["Server"] = "webserv/1.0";
    
    _headers["Connection"] = "close";
    
    std::ostringstream oss;
    oss << "HTTP/1.1 " << _statusCode << " " << _statusMessage << "\r\n";
    
    std::map<std::string, std::string>::iterator it;
    for (it = _headers.begin(); it != _headers.end(); ++it) {
        oss << it->first << ": " << it->second << "\r\n";
    }
    
    oss << "\r\n";
    oss << _body;
    
    _rawResponse = oss.str();
    _built = true;
}

void Response::buildErrorResponse(int code) {
    _statusCode = code;
    setStatusMessage();
    _headers["Connection"] = "close";
    
    std::string errorPagePath;
    if (_serverConfig) {
        errorPagePath = _serverConfig->getErrorPage(code);
        if (!errorPagePath.empty()) {
            std::string root = _serverConfig->getRoot();
            std::string fullPath = root + "/" + errorPagePath;
            if (Utils::fileExists(fullPath) && Utils::isReadable(fullPath)) {
                _body = Utils::readFile(fullPath);
                _headers["Content-Type"] = "text/html";
                buildResponse();
                return;
            }
        }
    }
    
    buildDefaultErrorPage();
    buildResponse();
}

void Response::buildDefaultErrorPage() {
    std::ostringstream oss;
    oss << "<!DOCTYPE html>\n"
        << "<html>\n<head>\n"
        << "<title>" << _statusCode << " " << _statusMessage << "</title>\n"
        << "<style>body{font-family:Arial,sans-serif;text-align:center;padding:50px;}"
        << "h1{font-size:50px;margin-bottom:10px;}"
        << "p{font-size:20px;color:#666;}</style>\n"
        << "</head>\n<body>\n"
        << "<h1>" << _statusCode << "</h1>\n"
        << "<p>" << _statusMessage << "</p>\n"
        << "<hr>\n<p>webserv/1.0</p>\n"
        << "</body>\n</html>\n";
    
    _body = oss.str();
    _headers["Content-Type"] = "text/html";
}

void Response::buildRedirectResponse(int code, const std::string& location) {
    _statusCode = code;
    setStatusMessage();
    _headers["Location"] = location;
    
    std::ostringstream oss;
    oss << "<!DOCTYPE html>\n<html>\n<head>\n"
        << "<title>Redirect</title>\n</head>\n<body>\n"
        << "<h1>Redirecting...</h1>\n"
        << "<p>If you are not redirected, <a href=\"" << location << "\">click here</a>.</p>\n"
        << "</body>\n</html>\n";
    
    _body = oss.str();
    _headers["Content-Type"] = "text/html";
    buildResponse();
}

void Response::buildDirectoryListing(const std::string& path, const std::string& uri) {
    _body = Utils::generateDirectoryListing(path, uri);
    _headers["Content-Type"] = "text/html";
    _statusCode = HTTP_OK;
    buildResponse();
}

const std::string& Response::getRawResponse() const {
    return _rawResponse;
}

int Response::getStatusCode() const {
    return _statusCode;
}

bool Response::isBuilt() const {
    return _built;
}

void Response::reset() {
    _statusCode = HTTP_OK;
    _statusMessage.clear();
    _headers.clear();
    _body.clear();
    _rawResponse.clear();
    _built = false;
}