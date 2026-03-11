#include "ServerConfig.hpp"
#include "Utils.hpp"

ServerConfig::ServerConfig()
    : _host("0.0.0.0")
    , _port(80)
    , _root("www")
    , _index("index.html")
    , _clientMaxBodySize(1048576) {
}

ServerConfig::ServerConfig(const ServerConfig& other) {
    *this = other;
}

ServerConfig& ServerConfig::operator=(const ServerConfig& other) {
    if (this != &other) {
        _host = other._host;
        _port = other._port;
        _serverNames = other._serverNames;
        _root = other._root;
        _index = other._index;
        _errorPages = other._errorPages;
        _clientMaxBodySize = other._clientMaxBodySize;
        _locations = other._locations;
    }
    return *this;
}

ServerConfig::~ServerConfig() {}

void ServerConfig::setHost(const std::string& host) {
    _host = host;
}

void ServerConfig::setPort(int port) {
    _port = port;
}

void ServerConfig::addServerName(const std::string& name) {
    _serverNames.push_back(name);
}

void ServerConfig::setRoot(const std::string& root) {
    _root = root;
}

void ServerConfig::setIndex(const std::string& index) {
    _index = index;
}

void ServerConfig::addErrorPage(int code, const std::string& path) {
    _errorPages[code] = path;
}

void ServerConfig::setClientMaxBodySize(size_t size) {
    _clientMaxBodySize = size;
}

void ServerConfig::addLocation(const Location& location) {
    _locations.push_back(location);
}

const std::string& ServerConfig::getHost() const {
    return _host;
}

int ServerConfig::getPort() const {
    return _port;
}

const std::vector<std::string>& ServerConfig::getServerNames() const {
    return _serverNames;
}

const std::string& ServerConfig::getRoot() const {
    return _root;
}

const std::string& ServerConfig::getIndex() const {
    return _index;
}

const std::map<int, std::string>& ServerConfig::getErrorPages() const {
    return _errorPages;
}

std::string ServerConfig::getErrorPage(int code) const {
    std::map<int, std::string>::const_iterator it = _errorPages.find(code);
    if (it != _errorPages.end())
        return it->second;
    return "";
}

size_t ServerConfig::getClientMaxBodySize() const {
    return _clientMaxBodySize;
}

const std::vector<Location>& ServerConfig::getLocations() const {
    return _locations;
}

const Location* ServerConfig::findLocation(const std::string& uri) const {
    const Location* bestMatch = NULL;
    size_t bestMatchLen = 0;
    
    std::string normalizedUri = uri;
    // Remove trailing slash for matching (except for "/")
    while (normalizedUri.length() > 1 && normalizedUri[normalizedUri.length() - 1] == '/') {
        normalizedUri = normalizedUri.substr(0, normalizedUri.length() - 1);
    }
    
    for (size_t i = 0; i < _locations.size(); ++i) {
        std::string locPath = _locations[i].getPath();
        
        // Remove trailing slash from location path (except for "/")
        while (locPath.length() > 1 && locPath[locPath.length() - 1] == '/') {
            locPath = locPath.substr(0, locPath.length() - 1);
        }
        
        bool matches = false;
        
        if (locPath == "/") {
            // Root location matches everything
            matches = true;
        }
        else if (normalizedUri == locPath) {
            // Exact match
            matches = true;
        }
        else if (Utils::startsWith(normalizedUri, locPath + "/")) {
            // Prefix match with path separator
            matches = true;
        }
        else if (Utils::startsWith(normalizedUri, locPath) && normalizedUri.length() == locPath.length()) {
            // Exact match
            matches = true;
        }
        
        if (matches && locPath.length() > bestMatchLen) {
            bestMatch = &_locations[i];
            bestMatchLen = locPath.length();
        }
    }
    
    return bestMatch;
}

bool ServerConfig::matchServerName(const std::string& host) const {
    if (_serverNames.empty())
        return true;
    
    std::string hostLower = Utils::toLower(host);
    size_t colonPos = hostLower.find(':');
    if (colonPos != std::string::npos)
        hostLower = hostLower.substr(0, colonPos);
    
    for (size_t i = 0; i < _serverNames.size(); ++i) {
        if (Utils::toLower(_serverNames[i]) == hostLower)
            return true;
    }
    return false;
}