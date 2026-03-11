#include "Config.hpp"
#include "Utils.hpp"

Config::Config() {}

Config::Config(const std::string& filename) {
    parse(filename);
}

Config::Config(const Config& other) {
    *this = other;
}

Config& Config::operator=(const Config& other) {
    if (this != &other) {
        _servers = other._servers;
    }
    return *this;
}

Config::~Config() {}

void Config::parse(const std::string& filename) {
    std::ifstream file(filename.c_str());
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open configuration file: " + filename);
    }
    
    std::string content;
    std::string line;
    
    while (std::getline(file, line)) {
        // Remove comments
        size_t commentPos = line.find('#');
        if (commentPos != std::string::npos)
            line = line.substr(0, commentPos);
        content += line + "\n";
    }
    file.close();
    
    size_t pos = 0;
    while (pos < content.length()) {
        // Find "server" keyword
        pos = content.find("server", pos);
        if (pos == std::string::npos)
            break;
        
        // Make sure it's not part of another word
        if (pos > 0 && (std::isalnum(content[pos - 1]) || content[pos - 1] == '_')) {
            pos++;
            continue;
        }
        
        size_t afterServer = pos + 6;
        if (afterServer < content.length() && std::isalnum(content[afterServer])) {
            pos++;
            continue;
        }
        
        // Find opening brace
        size_t braceStart = content.find('{', pos);
        if (braceStart == std::string::npos)
            break;
        
        // Find matching closing brace
        size_t braceEnd = findMatchingBrace(content, braceStart);
        if (braceEnd == std::string::npos) {
            throw std::runtime_error("Mismatched braces in server block");
        }
        
        std::string serverBlock = content.substr(braceStart + 1, braceEnd - braceStart - 1);
        
        ServerConfig server;
        parseServerContent(serverBlock, server);
        _servers.push_back(server);
        
        std::cout << "[CONFIG] Added server on port " << server.getPort() << std::endl;
        
        pos = braceEnd + 1;
    }
    
    if (_servers.empty()) {
        throw std::runtime_error("No server blocks found in configuration");
    }
    
    validate();
    std::cout << "[CONFIG] Total servers: " << _servers.size() << std::endl;
}

size_t Config::findMatchingBrace(const std::string& content, size_t openPos) {
    if (openPos >= content.length() || content[openPos] != '{')
        return std::string::npos;
    
    int count = 1;
    size_t pos = openPos + 1;
    
    while (pos < content.length() && count > 0) {
        if (content[pos] == '{')
            count++;
        else if (content[pos] == '}')
            count--;
        pos++;
    }
    
    if (count == 0)
        return pos - 1;
    return std::string::npos;
}

void Config::parseServerContent(const std::string& content, ServerConfig& server) {
    size_t pos = 0;
    
    while (pos < content.length()) {
        // Skip whitespace
        while (pos < content.length() && std::isspace(content[pos]))
            pos++;
        
        if (pos >= content.length())
            break;
        
        // Check for location block
        if (content.compare(pos, 8, "location") == 0) {
            pos += 8;
            
            // Skip whitespace
            while (pos < content.length() && std::isspace(content[pos]))
                pos++;
            
            // Get path (until { or whitespace)
            size_t pathStart = pos;
            while (pos < content.length() && content[pos] != '{' && !std::isspace(content[pos]))
                pos++;
            
            std::string path = content.substr(pathStart, pos - pathStart);
            
            // Normalize path
            while (path.length() > 1 && path[path.length() - 1] == '/')
                path = path.substr(0, path.length() - 1);
            
            // Find opening brace
            size_t braceStart = content.find('{', pos);
            if (braceStart == std::string::npos)
                break;
            
            // Find matching closing brace
            size_t braceEnd = findMatchingBrace(content, braceStart);
            if (braceEnd == std::string::npos)
                break;
            
            std::string locationBlock = content.substr(braceStart + 1, braceEnd - braceStart - 1);
            
            Location location;
            location.setPath(path);
            location.setRoot(server.getRoot());
            location.setIndex(server.getIndex());
            location.setClientMaxBodySize(server.getClientMaxBodySize());
            
            parseLocationContent(locationBlock, location);
            server.addLocation(location);
            
            std::cout << "[CONFIG]   Location: " << path << std::endl;
            
            pos = braceEnd + 1;
        }
        else {
            // Parse directive until semicolon or newline
            size_t lineEnd = pos;
            while (lineEnd < content.length() && content[lineEnd] != '\n' && content[lineEnd] != ';')
                lineEnd++;
            
            std::string line = content.substr(pos, lineEnd - pos);
            line = Utils::trim(line);
            
            if (!line.empty() && line[0] != '#') {
                parseDirective(line, server);
            }
            
            pos = lineEnd + 1;
        }
    }
}

void Config::parseLocationContent(const std::string& content, Location& location) {
    size_t pos = 0;
    
    while (pos < content.length()) {
        // Skip whitespace
        while (pos < content.length() && std::isspace(content[pos]))
            pos++;
        
        if (pos >= content.length())
            break;
        
        // Find end of line (semicolon or newline)
        size_t lineEnd = pos;
        while (lineEnd < content.length() && content[lineEnd] != '\n' && content[lineEnd] != ';')
            lineEnd++;
        
        std::string line = content.substr(pos, lineEnd - pos);
        line = Utils::trim(line);
        
        if (!line.empty() && line[0] != '#' && line != "{" && line != "}") {
            parseLocationDirective(line, location);
        }
        
        pos = lineEnd + 1;
    }
}

void Config::parseServerBlock(std::ifstream& file, ServerConfig& server, int& lineNum) {
    (void)file; (void)server; (void)lineNum;
}

void Config::parseLocationBlock(std::ifstream& file, Location& location, int& lineNum) {
    (void)file; (void)location; (void)lineNum;
}

void Config::parseDirective(const std::string& line, ServerConfig& server) {
    std::string cleanLine = line;
    
    if (!cleanLine.empty() && cleanLine[cleanLine.length() - 1] == ';')
        cleanLine = cleanLine.substr(0, cleanLine.length() - 1);
    
    cleanLine = Utils::trim(cleanLine);
    if (cleanLine.empty())
        return;
    
    std::vector<std::string> parts = Utils::split(cleanLine, ' ');
    if (parts.empty())
        return;
    
    std::string directive = parts[0];
    
    if (directive == "listen" && parts.size() >= 2) {
        std::string value = parts[1];
        size_t colonPos = value.find(':');
        if (colonPos != std::string::npos) {
            server.setHost(value.substr(0, colonPos));
            server.setPort(Utils::stringToInt(value.substr(colonPos + 1)));
        }
        else {
            server.setPort(Utils::stringToInt(value));
        }
    }
    else if (directive == "host" && parts.size() >= 2) {
        server.setHost(parts[1]);
    }
    else if (directive == "server_name" && parts.size() >= 2) {
        for (size_t i = 1; i < parts.size(); ++i)
            server.addServerName(parts[i]);
    }
    else if (directive == "root" && parts.size() >= 2) {
        server.setRoot(parts[1]);
    }
    else if (directive == "index" && parts.size() >= 2) {
        server.setIndex(parts[1]);
    }
    else if (directive == "error_page" && parts.size() >= 3) {
        int code = Utils::stringToInt(parts[1]);
        server.addErrorPage(code, parts[2]);
    }
    else if (directive == "client_max_body_size" && parts.size() >= 2) {
        std::string sizeStr = parts[1];
        size_t size = 0;
        char suffix = sizeStr[sizeStr.length() - 1];
        
        if (suffix == 'k' || suffix == 'K')
            size = Utils::stringToSizeT(sizeStr.substr(0, sizeStr.length() - 1)) * 1024;
        else if (suffix == 'm' || suffix == 'M')
            size = Utils::stringToSizeT(sizeStr.substr(0, sizeStr.length() - 1)) * 1024 * 1024;
        else if (suffix == 'g' || suffix == 'G')
            size = Utils::stringToSizeT(sizeStr.substr(0, sizeStr.length() - 1)) * 1024 * 1024 * 1024;
        else
            size = Utils::stringToSizeT(sizeStr);
        server.setClientMaxBodySize(size);
    }
}

void Config::parseLocationDirective(const std::string& line, Location& location) {
    std::string cleanLine = line;
    
    if (!cleanLine.empty() && cleanLine[cleanLine.length() - 1] == ';')
        cleanLine = cleanLine.substr(0, cleanLine.length() - 1);
    
    cleanLine = Utils::trim(cleanLine);
    if (cleanLine.empty())
        return;
    
    std::vector<std::string> parts = Utils::split(cleanLine, ' ');
    if (parts.empty())
        return;
    
    std::string directive = parts[0];
    
    if (directive == "root" && parts.size() >= 2) {
        location.setRoot(parts[1]);
    }
    else if (directive == "index" && parts.size() >= 2) {
        location.setIndex(parts[1]);
    }
    else if (directive == "allowed_methods" || directive == "methods" || directive == "limit_except") {
        for (size_t i = 1; i < parts.size(); ++i) {
            location.addAllowedMethod(Utils::toUpper(parts[i]));
        }
    }
    else if (directive == "autoindex" && parts.size() >= 2) {
        location.setAutoindex(parts[1] == "on" || parts[1] == "true" || parts[1] == "1");
    }
    else if (directive == "return" && parts.size() >= 3) {
        location.setRedirect(Utils::stringToInt(parts[1]), parts[2]);
    }
    else if (directive == "upload_dir" && parts.size() >= 2) {
        location.setUploadDir(parts[1]);
        location.setUploadEnabled(true);
    }
    else if (directive == "upload_enable" && parts.size() >= 2) {
        location.setUploadEnabled(parts[1] == "on" || parts[1] == "true" || parts[1] == "1");
    }
    else if (directive == "cgi_extension" && parts.size() >= 3) {
        location.addCgiExtension(parts[1], parts[2]);
        std::cout << "[CONFIG]     CGI: " << parts[1] << " -> " << parts[2] << std::endl;
    }
    else if (directive == "client_max_body_size" && parts.size() >= 2) {
        std::string sizeStr = parts[1];
        size_t size = 0;
        char suffix = sizeStr[sizeStr.length() - 1];
        
        if (suffix == 'k' || suffix == 'K')
            size = Utils::stringToSizeT(sizeStr.substr(0, sizeStr.length() - 1)) * 1024;
        else if (suffix == 'm' || suffix == 'M')
            size = Utils::stringToSizeT(sizeStr.substr(0, sizeStr.length() - 1)) * 1024 * 1024;
        else
            size = Utils::stringToSizeT(sizeStr);
        location.setClientMaxBodySize(size);
    }
}

const std::vector<ServerConfig>& Config::getServers() const {
    return _servers;
}

const ServerConfig* Config::findServer(const std::string& host, int port) const {
    const ServerConfig* defaultServer = NULL;
    
    for (size_t i = 0; i < _servers.size(); ++i) {
        if (_servers[i].getPort() == port) {
            if (defaultServer == NULL)
                defaultServer = &_servers[i];
            if (_servers[i].matchServerName(host))
                return &_servers[i];
        }
    }
    return defaultServer;
}

void Config::validate() const {
    for (size_t i = 0; i < _servers.size(); ++i) {
        if (_servers[i].getPort() <= 0 || _servers[i].getPort() > 65535) {
            throw std::runtime_error("Invalid port number");
        }
    }
}