#include "Client.hpp"
#include "Utils.hpp"
#include "MimeTypes.hpp"

static std::string clientStatusText(int code) {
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


Client::Client()
    : _fd(-1)
    , _port(0)
    , _state(READING_REQUEST)
    , _lastActivity(time(NULL))
    , _serverConfig(NULL)
    , _bytesSent(0)
    , _cgi(NULL)
    , _keepAlive(true)
    , _responseFileFd(-1)
    , _responseFilePath("")
    , _responseFileRemaining(0) {
}

Client::Client(int fd, const std::string& ip, int port)
    : _fd(fd)
    , _ip(ip)
    , _port(port)
    , _state(READING_REQUEST)
    , _lastActivity(time(NULL))
    , _serverConfig(NULL)
    , _bytesSent(0)
    , _cgi(NULL)
    , _keepAlive(true)
    , _responseFileFd(-1)
    , _responseFilePath("")
    , _responseFileRemaining(0) {
}

Client::Client(const Client& other)
    : _fd(other._fd)
    , _ip(other._ip)
    , _port(other._port)
    , _request(other._request)
    , _response(other._response)
    , _state(other._state)
    , _lastActivity(other._lastActivity)
    , _serverConfig(other._serverConfig)
    , _responseBuffer(other._responseBuffer)
    , _bytesSent(other._bytesSent)
    , _cgi(NULL)
    , _keepAlive(other._keepAlive)
    , _responseFileFd(-1)
    , _responseFilePath("")
    , _responseFileRemaining(0) {
}

Client& Client::operator=(const Client& other) {
    if (this != &other) {
        cleanupResponseFile();
        if (_cgi) {
            _cgi->kill();
            delete _cgi;
            _cgi = NULL;
        }

        _fd = other._fd;
        _ip = other._ip;
        _port = other._port;
        _request = other._request;
        _response = other._response;
        _state = other._state;
        _lastActivity = other._lastActivity;
        _serverConfig = other._serverConfig;
        _responseBuffer = other._responseBuffer;
        _bytesSent = other._bytesSent;
        _keepAlive = other._keepAlive;

        _cgi = NULL;
        _responseFileFd = -1;
        _responseFilePath.clear();
        _responseFileRemaining = 0;
    }
    return *this;
}

Client::~Client() {
    cleanupResponseFile();
    if (_cgi) {
        _cgi->kill();
        delete _cgi;
        _cgi = NULL;
    }
}

void Client::handlePut() {
    const Location* loc = findLocation();

    if (!loc || !loc->getUploadEnabled() || loc->getUploadDir().empty()) {
        _response.buildErrorResponse(HTTP_METHOD_NOT_ALLOWED);
        return;
    }

    std::string uploadDir = loc->getUploadDir();
    if (!Utils::isDirectory(uploadDir)) {
        _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
        return;
    }

    std::string uri = _request.getPath();
    std::string filename;

    size_t lastSlash = uri.rfind('/');
    if (lastSlash != std::string::npos && lastSlash + 1 < uri.length())
        filename = uri.substr(lastSlash + 1);

    if (filename.empty())
        filename = "put_" + Utils::intToString(static_cast<int>(time(NULL)));

    std::string filePath = uploadDir + "/" + filename;
    bool existed = Utils::fileExists(filePath);

    if (_request.isBodyInFile()) {
        std::ifstream src(_request.getBodyFilePath().c_str(), std::ios::in | std::ios::binary);
        std::ofstream dst(filePath.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);

        if (!src.is_open() || !dst.is_open()) {
            _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
            return;
        }

        char buffer[65536];
        while (src.good()) {
            src.read(buffer, sizeof(buffer));
            std::streamsize count = src.gcount();
            if (count > 0)
                dst.write(buffer, count);
        }

        if (!dst.good()) {
            _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
            return;
        }
    } else {
        if (!Utils::writeFile(filePath, _request.getBody())) {
            _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
            return;
        }
    }

    _response.setStatusCode(existed ? HTTP_OK : HTTP_CREATED);
    _response.setBody("<html><body><h1>PUT OK</h1></body></html>");
    _response.setHeader("Content-Type", "text/html");
    _response.buildResponse();
}

void Client::cleanupResponseFile() {
    if (_responseFileFd != -1) {
        ::close(_responseFileFd);
        _responseFileFd = -1;
    }
    if (!_responseFilePath.empty()) {
        Utils::deleteFile(_responseFilePath);
        _responseFilePath.clear();
    }
    _responseFileRemaining = 0;
}

/* bool Client::readData() {
    if (_request.hasError()) {
        _keepAlive = false;
        _state = WRITING_RESPONSE;
        return true;
    }

    char buffer[BUFFER_SIZE];
    ssize_t bytesRead = recv(_fd, buffer, sizeof(buffer), 0);

    if (bytesRead == 0) {
        _state = CLOSED;
        return false;
    }
    if (bytesRead < 0) {
        return true;
    }

    updateActivity();

    if (_serverConfig)
        _request.setMaxBodySize(_serverConfig->getClientMaxBodySize());

    _request.appendData(buffer, static_cast<size_t>(bytesRead));

    if (_request.parse()) {
        if (_request.hasError()) {
            _keepAlive = false;
            _response.setServerConfig(_serverConfig);
            _response.buildErrorResponse(_request.getErrorCode());
            _state = WRITING_RESPONSE;
            _responseBuffer = _response.getRawResponse();
            return true;
        }

        if (_request.isComplete()) {
            _state = PROCESSING;
            processRequest();
            return true;
        }
    }

    return true;
} */
bool Client::readData() {
    if (_request.hasError()) {
        _keepAlive = false;
        _state = WRITING_RESPONSE;
        return true;
    }

    char buffer[BUFFER_SIZE];
    ssize_t bytesRead = recv(_fd, buffer, sizeof(buffer), 0);

    if (bytesRead == 0) {
        _state = CLOSED;
        return false;
    }
    if (bytesRead < 0) {
        return true;
    }

    updateActivity();

    if (_serverConfig)
        _request.setMaxBodySize(_serverConfig->getClientMaxBodySize());

    _request.appendData(buffer, static_cast<size_t>(bytesRead));

    if (_request.parse()) {
        if (_request.hasError()) {
            _keepAlive = false;
            _response.setServerConfig(_serverConfig);
            _response.buildErrorResponse(_request.getErrorCode());
            _state = WRITING_RESPONSE;
            _responseBuffer = _response.getRawResponse();
            return true;
        }

        if (_request.isComplete()) {
            _state = PROCESSING;
            processRequest();
            return true;
        }
    }

    return true;
}
/* bool Client::writeData() {
    while (true) {
        if (!_responseBuffer.empty()) {
            size_t remaining = _responseBuffer.size() - _bytesSent;
            ssize_t bytesWritten = send(_fd, _responseBuffer.c_str() + _bytesSent, remaining, 0);

            if (bytesWritten == 0) {
                cleanupResponseFile();
                _state = CLOSED;
                return false;
            }
            if (bytesWritten < 0) {
                return true;
            }

            updateActivity();
            _bytesSent += static_cast<size_t>(bytesWritten);

            if (_bytesSent < _responseBuffer.size())
                return true;

            _responseBuffer.clear();
            _bytesSent = 0;
        }

        if (_responseFileFd != -1 && _responseFileRemaining > 0) {
            char chunk[65536];
            size_t toRead = _responseFileRemaining > sizeof(chunk) ? sizeof(chunk) : _responseFileRemaining;
            ssize_t bytesRead = read(_responseFileFd, chunk, toRead);

            if (bytesRead == 0) {
                cleanupResponseFile();
                break;
            }
            if (bytesRead < 0) {
                cleanupResponseFile();
                _state = CLOSED;
                return false;
            }

            _responseFileRemaining -= static_cast<size_t>(bytesRead);
            _responseBuffer.assign(chunk, bytesRead);
            _bytesSent = 0;
            continue;
        }

        if (_responseFileFd != -1 && _responseFileRemaining == 0)
            cleanupResponseFile();

        _keepAlive = false;
        _state = CLOSED;
        return true;
    }

    _keepAlive = false;
    _state = CLOSED;
    return true;
} */
bool Client::writeData() {
    while (true) {
        if (!_responseBuffer.empty()) {
            size_t remaining = _responseBuffer.size() - _bytesSent;
            ssize_t bytesWritten = send(_fd, _responseBuffer.c_str() + _bytesSent, remaining, 0);

            if (bytesWritten == 0) {
                cleanupResponseFile();
                _state = CLOSED;
                return false;
            }
            if (bytesWritten < 0) {
                return true;
            }

            updateActivity();
            _bytesSent += static_cast<size_t>(bytesWritten);

            if (_bytesSent < _responseBuffer.size())
                return true;

            _responseBuffer.clear();
            _bytesSent = 0;
        }

        if (_responseFileFd != -1 && _responseFileRemaining > 0) {
            char chunk[65536];
            size_t toRead = _responseFileRemaining > sizeof(chunk) ? sizeof(chunk) : _responseFileRemaining;
            ssize_t bytesRead = read(_responseFileFd, chunk, toRead);

            if (bytesRead <= 0) {
                cleanupResponseFile();
                _state = CLOSED;
                return false;
            }

            _responseFileRemaining -= static_cast<size_t>(bytesRead);
            _responseBuffer.assign(chunk, bytesRead);
            _bytesSent = 0;
            continue;
        }

        if (_responseFileFd != -1 && _responseFileRemaining == 0)
            cleanupResponseFile();

        _keepAlive = false;
        _state = CLOSED;
        return true;
    }
}

bool Client::prepareCgiFileResponse() {
    if (!_cgi || !_cgi->isOutputInFile())
        return false;

    int fd = open(_cgi->getOutputFilePath().c_str(), O_RDONLY);
    if (fd == -1)
        return false;

    std::string raw;
    char buf[1024];
    size_t bodyOffset = 0;
    size_t sepLen = 0;

    while (raw.size() < 65536) {
        ssize_t bytesRead = read(fd, buf, sizeof(buf));
        if (bytesRead <= 0)
            break;
        raw.append(buf, bytesRead);

        size_t pos = raw.find("\r\n\r\n");
        if (pos != std::string::npos) {
            bodyOffset = pos + 4;
            sepLen = 4;
            break;
        }
        pos = raw.find("\n\n");
        if (pos != std::string::npos) {
            bodyOffset = pos + 2;
            sepLen = 2;
            break;
        }
    }

    if (sepLen == 0) {
        ::close(fd);
        return false;
    }

    std::string headerPart = raw.substr(0, bodyOffset - sepLen);

    int statusCode = HTTP_OK;
    bool hasContentType = false;
    std::map<std::string, std::string> headers;

    std::istringstream iss(headerPart);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);

        if (line.empty())
            continue;

        size_t colonPos = line.find(':');
        if (colonPos == std::string::npos)
            continue;

        std::string name = Utils::trim(line.substr(0, colonPos));
        std::string value = Utils::trim(line.substr(colonPos + 1));
        std::string lower = Utils::toLower(name);

        if (lower == "status") {
            std::istringstream statusStream(value);
            statusStream >> statusCode;
            if (!statusStream)
                statusCode = HTTP_OK;
        } else {
            headers[name] = value;
            if (lower == "content-type")
                hasContentType = true;
        }
    }

    if (!hasContentType)
        headers["Content-Type"] = "text/html";

    size_t skip = bodyOffset;
    ::close(fd);
    fd = open(_cgi->getOutputFilePath().c_str(), O_RDONLY);
    if (fd == -1)
        return false;

    while (skip > 0) {
        char tmp[1024];
        size_t want = skip > sizeof(tmp) ? sizeof(tmp) : skip;
        ssize_t bytesRead = read(fd, tmp, want);
        if (bytesRead <= 0) {
            ::close(fd);
            return false;
        }
        skip -= static_cast<size_t>(bytesRead);
    }

    size_t bodyLength = _cgi->getOutputSize() - bodyOffset;

    std::ostringstream oss;
    oss << "HTTP/1.1 " << statusCode << " " << clientStatusText(statusCode) << "\r\n";
    headers["Content-Length"] = Utils::intToString(bodyLength);
    headers["Date"] = Utils::getCurrentTime();
    headers["Server"] = "webserv/1.0";
    headers["Connection"] = "close";

    std::map<std::string, std::string>::iterator it;
    for (it = headers.begin(); it != headers.end(); ++it)
        oss << it->first << ": " << it->second << "\r\n";
    oss << "\r\n";

    _responseBuffer = oss.str();
    _bytesSent = 0;
    _responseFileFd = fd;
    _responseFilePath = _cgi->getOutputFilePath();
    _responseFileRemaining = bodyLength;
    return true;
}

void Client::setServerConfig(const ServerConfig* config) {
    _serverConfig = config;
}

void Client::updateActivity() {
    _lastActivity = time(NULL);
}

bool Client::isTimedOut(int timeout) const {
    return (time(NULL) - _lastActivity) > timeout;
}

int Client::getFd() const {
    return _fd;
}

ClientState Client::getState() const {
    return _state;
}

Request& Client::getRequest() {
    return _request;
}

Response& Client::getResponse() {
    return _response;
}

CGI* Client::getCgi() {
    return _cgi;
}

bool Client::hasDataToSend() const {
    if (_bytesSent < _responseBuffer.size())
        return true;
    if (_responseFileFd != -1 && _responseFileRemaining > 0)
        return true;
    return false;
}

bool Client::isKeepAlive() const {
    return _keepAlive;
}

void Client::reset() {
    cleanupResponseFile();
    _request.reset();
    _response.reset();
    _state = READING_REQUEST;
    _responseBuffer.clear();
    _bytesSent = 0;
    if (_cgi) {
        _cgi->kill();
        delete _cgi;
        _cgi = NULL;
    }
}

void Client::close() {
    cleanupResponseFile();
    if (_fd != -1) {
        ::close(_fd);
        _fd = -1;
    }
    _state = CLOSED;
    if (_cgi) {
        _cgi->kill();
        delete _cgi;
        _cgi = NULL;
    }
}

const Location* Client::findLocation() {
    if (!_serverConfig)
        return NULL;
    return _serverConfig->findLocation(_request.getPath());
}

std::string Client::resolvePath(const std::string& uri) {
    std::string root = "www";
    const Location* loc = findLocation();

    // 1. Get server root first
    if (_serverConfig) {
        root = _serverConfig->getRoot();
    }

    std::string requestPath = uri;

    // 2. Override with location root if it exists
    if (loc) {
        std::string locRoot = loc->getRoot(); // Adapt to your getter name
        if (!locRoot.empty()) {
            root = locRoot;
            
            // Tester expects ALIAS behavior for /directory: 
            // /directory/youpi.bad_extension -> YoupiBanane/youpi.bad_extension
            std::string locPath = loc->getPath(); // Adapt to your getter name
            if (requestPath.find(locPath) == 0) {
                requestPath = requestPath.substr(locPath.length());
            }
        }
    }

    // 3. Clean up slashes
    while (!root.empty() && root[root.length() - 1] == '/') {
        root = root.substr(0, root.length() - 1);
    }
    if (requestPath.empty() || requestPath[0] != '/') {
        requestPath = "/" + requestPath;
    }

    std::string result = root + requestPath;
    return result;
}

void Client::processRequest() {
    _response.setServerConfig(_serverConfig);

    const Location* loc = findLocation();
    _response.setLocation(loc);

    if (loc && loc->hasRedirect()) {
        _response.buildRedirectResponse(loc->getRedirectCode(), loc->getRedirect());
        _state = WRITING_RESPONSE;
        _responseBuffer = _response.getRawResponse();
        return;
    }

    if (loc && !loc->isMethodAllowed(_request.getMethod())) {
        _response.buildErrorResponse(HTTP_METHOD_NOT_ALLOWED);
        _state = WRITING_RESPONSE;
        _responseBuffer = _response.getRawResponse();
        return;
    }

    size_t maxBodySize = 1048576;
    if (_serverConfig)
        maxBodySize = _serverConfig->getClientMaxBodySize();
    if (loc && loc->getClientMaxBodySize() > 0)
        maxBodySize = loc->getClientMaxBodySize();

    if ( _request.getBodySize() > maxBodySize) {
        _keepAlive = false;
        _response.buildErrorResponse(HTTP_PAYLOAD_TOO_LARGE);
        _state = WRITING_RESPONSE;
        _responseBuffer = _response.getRawResponse();
        return;
    }

    std::string path = resolvePath(_request.getPath());
    std::string ext = Utils::getFileExtension(path);

    if (_request.getMethod() == "POST" && loc && !ext.empty() && loc->hasCgi(ext)) {
        std::string cgiPath = loc->getCgiPath(ext);

        handleCgi(cgiPath, path);
        return;
    }

    if (_request.getMethod() == "GET") {
        handleGet();
    }
    else if (_request.getMethod() == "POST") {
        handlePost();
    }
    else if (_request.getMethod() == "PUT") {
        handlePut();
    }
    else if (_request.getMethod() == "DELETE") {
        handleDelete();
    }
    else {
        _response.buildErrorResponse(HTTP_METHOD_NOT_ALLOWED);
    }

    _state = WRITING_RESPONSE;
    _responseBuffer = _response.getRawResponse();
}

void Client::handleGet() {
    std::string uri = _request.getPath();
    std::string path = resolvePath(uri);
    const Location* loc = findLocation();
    
    // Check if path exists
    if (!Utils::fileExists(path)) {
        _response.buildErrorResponse(HTTP_NOT_FOUND);
        return;
    }
    
    // If path is a directory
    if (Utils::isDirectory(path)) {
        
        // Redirect if no trailing slash in URI
        if (uri.empty() || uri[uri.length() - 1] != '/') {
            _response.buildRedirectResponse(HTTP_MOVED_PERMANENTLY, uri + "/");
            return;
        }
        
        // Ensure path has trailing slash
        if (path[path.length() - 1] != '/') {
            path += "/";
        }
        
        // Try index file
        std::string indexFile = "index.html";
        if (_serverConfig) {
            indexFile = _serverConfig->getIndex();
        }
        if (loc && !loc->getIndex().empty()) {
            indexFile = loc->getIndex();
        }
        
        std::string indexPath = path + indexFile;
        
        if (Utils::fileExists(indexPath) && !Utils::isDirectory(indexPath)) {
            std::string content = Utils::readFile(indexPath);
            std::string mimeType = MimeTypes::getMimeTypeForFile(indexPath);
            _response.setStatusCode(HTTP_OK);
            _response.setBody(content);
            _response.setHeader("Content-Type", mimeType);
            _response.buildResponse();
            return;
        }
        
        // Check autoindex
        bool autoindex = false;
        if (loc) {
            autoindex = loc->getAutoindex();
        }
        
        if (autoindex) {
            std::string listing = Utils::generateDirectoryListing(path, uri);
            if (!listing.empty()) {
                _response.setStatusCode(HTTP_OK);
                _response.setBody(listing);
                _response.setHeader("Content-Type", "text/html");
                _response.buildResponse();
                return;
            }
        }
        
        // No index file and no autoindex
        _response.buildErrorResponse(HTTP_NOT_FOUND);
        return;
    }
    
    // Regular file
    if (!Utils::isReadable(path)) {
        _response.buildErrorResponse(HTTP_FORBIDDEN);
        return;
    }
    
    std::string content = Utils::readFile(path);
    std::string mimeType = MimeTypes::getMimeTypeForFile(path);
    
    _response.setStatusCode(HTTP_OK);
    _response.setBody(content);
    _response.setHeader("Content-Type", mimeType);
    _response.buildResponse();
}

/* void Client::handlePost() {
    const Location* loc = findLocation();
    std::string contentType = _request.getHeader("Content-Type");

    if (loc && loc->getUploadEnabled() && !loc->getUploadDir().empty()) {
        std::string uploadDir = loc->getUploadDir();

        if (!Utils::isDirectory(uploadDir)) {
            _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
            return;
        }

        std::string uploadedFileName;

        if (contentType.find("multipart/form-data") != std::string::npos) {
            size_t boundaryPos = contentType.find("boundary=");
            if (boundaryPos == std::string::npos) {
                _response.buildErrorResponse(HTTP_BAD_REQUEST);
                return;
            }

            std::string boundary = "--" + contentType.substr(boundaryPos + 9);
            size_t endPos = boundary.find_first_of(" \t\r\n;");
            if (endPos != std::string::npos)
                boundary = boundary.substr(0, endPos);

            const std::string& body = _request.getBody();
            size_t pos = 0;

            while ((pos = body.find(boundary, pos)) != std::string::npos) {
                pos += boundary.length();
                if (pos + 2 <= body.length() && body.substr(pos, 2) == "--")
                    break;

                size_t headerEnd = body.find("\r\n\r\n", pos);
                if (headerEnd == std::string::npos)
                    continue;

                std::string headers = body.substr(pos, headerEnd - pos);

                size_t filenamePos = headers.find("filename=\"");
                if (filenamePos == std::string::npos)
                    continue;

                filenamePos += 10;
                size_t filenameEnd = headers.find("\"", filenamePos);
                if (filenameEnd == std::string::npos)
                    continue;

                std::string filename = headers.substr(filenamePos, filenameEnd - filenamePos);
                if (filename.empty())
                    continue;

                size_t lastSlash = filename.rfind('/');
                if (lastSlash != std::string::npos)
                    filename = filename.substr(lastSlash + 1);
                lastSlash = filename.rfind('\\');
                if (lastSlash != std::string::npos)
                    filename = filename.substr(lastSlash + 1);

                size_t contentStart = headerEnd + 4;
                size_t contentEnd = body.find(boundary, contentStart);
                if (contentEnd == std::string::npos || contentEnd < 2)
                    continue;

                contentEnd -= 2;
                std::string fileContent = body.substr(contentStart, contentEnd - contentStart);

                std::string filePath = uploadDir + "/" + filename;
                if (!Utils::writeFile(filePath, fileContent)) {
                    _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
                    return;
                }
                uploadedFileName = filename;
                break;
            }

            if (uploadedFileName.empty()) {
                _response.buildErrorResponse(HTTP_BAD_REQUEST);
                return;
            }
        } else {
            uploadedFileName = "upload_" + Utils::intToString(static_cast<int>(time(NULL)));
            std::string filePath = uploadDir + "/" + uploadedFileName;

            if (!Utils::writeFile(filePath, _request.getBody())) {
                _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
                return;
            }
        }

        _response.setStatusCode(HTTP_CREATED);
        _response.setBody("<html><body><h1>Upload Successful</h1></body></html>");
        _response.setHeader("Content-Type", "text/html");
        _response.buildResponse();
        return;
    }

    _response.buildErrorResponse(HTTP_METHOD_NOT_ALLOWED);
} */

void Client::handlePost() {
    const Location* loc = findLocation();
    std::string contentType = _request.getHeader("Content-Type");

    if (loc && loc->getUploadEnabled() && !loc->getUploadDir().empty()) {
        std::string uploadDir = loc->getUploadDir();

        if (!Utils::isDirectory(uploadDir)) {
            _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
            return;
        }

        std::string uploadedFileName;

        if (contentType.find("multipart/form-data") != std::string::npos) {
            size_t boundaryPos = contentType.find("boundary=");
            if (boundaryPos == std::string::npos) {
                _response.buildErrorResponse(HTTP_BAD_REQUEST);
                return;
            }

            std::string boundary = "--" + contentType.substr(boundaryPos + 9);
            size_t endPos = boundary.find_first_of(" \t\r\n;");
            if (endPos != std::string::npos)
                boundary = boundary.substr(0, endPos);

            const std::string& body = _request.getBody();
            size_t pos = 0;

            while ((pos = body.find(boundary, pos)) != std::string::npos) {
                pos += boundary.length();
                if (pos + 2 <= body.length() && body.substr(pos, 2) == "--")
                    break;

                size_t headerEnd = body.find("\r\n\r\n", pos);
                if (headerEnd == std::string::npos)
                    continue;

                std::string headers = body.substr(pos, headerEnd - pos);

                size_t filenamePos = headers.find("filename=\"");
                if (filenamePos == std::string::npos)
                    continue;

                filenamePos += 10;
                size_t filenameEnd = headers.find("\"", filenamePos);
                if (filenameEnd == std::string::npos)
                    continue;

                std::string filename = headers.substr(filenamePos, filenameEnd - filenamePos);
                if (filename.empty())
                    continue;

                size_t lastSlash = filename.rfind('/');
                if (lastSlash != std::string::npos)
                    filename = filename.substr(lastSlash + 1);
                lastSlash = filename.rfind('\\');
                if (lastSlash != std::string::npos)
                    filename = filename.substr(lastSlash + 1);

                size_t contentStart = headerEnd + 4;
                size_t contentEnd = body.find(boundary, contentStart);
                if (contentEnd == std::string::npos || contentEnd < 2)
                    continue;

                contentEnd -= 2;
                std::string fileContent = body.substr(contentStart, contentEnd - contentStart);

                std::string filePath = uploadDir + "/" + filename;
                if (!Utils::writeFile(filePath, fileContent)) {
                    _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
                    return;
                }
                uploadedFileName = filename;
                break;
            }

            if (uploadedFileName.empty()) {
                _response.buildErrorResponse(HTTP_BAD_REQUEST);
                return;
            }
        } else {
            uploadedFileName = "upload_" + Utils::intToString(static_cast<int>(time(NULL)));
            std::string filePath = uploadDir + "/" + uploadedFileName;

            if (!Utils::writeFile(filePath, _request.getBody())) {
                _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
                return;
            }
        }

        _response.setStatusCode(HTTP_CREATED);
        _response.setBody("<html><body><h1>Upload Successful</h1></body></html>");
        _response.setHeader("Content-Type", "text/html");
        _response.buildResponse();
        return;
    }

    std::ostringstream oss;
    oss << "<!DOCTYPE html><html><head><title>POST OK</title></head><body>"
        << "<h1>POST Received</h1><p>Size: " << _request.getBody().size() << " bytes</p>"
        << "</body></html>";

    _response.setStatusCode(HTTP_OK);
    _response.setBody(oss.str());
    _response.setHeader("Content-Type", "text/html");
    _response.buildResponse();
}


void Client::handleDelete() {
    std::string path = resolvePath(_request.getPath());
    
    if (!Utils::fileExists(path)) {
        _response.buildErrorResponse(HTTP_NOT_FOUND);
        return;
    }
    
    if (Utils::isDirectory(path)) {
        _response.buildErrorResponse(HTTP_FORBIDDEN);
        return;
    }
    
    if (!Utils::deleteFile(path)) {
        _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
        return;
    }
    
    std::ostringstream oss;
    oss << "<!DOCTYPE html><html><head><title>Deleted</title></head><body>"
        << "<h1>File Deleted</h1><p><a href='/'>Home</a></p></body></html>";
    
    _response.setStatusCode(HTTP_OK);
    _response.setBody(oss.str());
    _response.setHeader("Content-Type", "text/html");
    _response.buildResponse();
}

void Client::handleCgi(const std::string& cgiPath, const std::string& scriptPath) {
    if (!Utils::fileExists(cgiPath)) {
        _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
        _state = WRITING_RESPONSE;
        _responseBuffer = _response.getRawResponse();
        return;
    }

    if (_cgi) {
        delete _cgi;
        _cgi = NULL;
    }

    _cgi = new CGI();
    if (!_cgi) {
        _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
        _state = WRITING_RESPONSE;
        _responseBuffer = _response.getRawResponse();
        return;
    }

    _cgi->setCgiPath(cgiPath);
    _cgi->setScriptPath(scriptPath);
    _cgi->setRequest(&_request);
    _cgi->setServerConfig(_serverConfig);
    _cgi->setLocation(findLocation());

    if (!_cgi->execute()) {
        delete _cgi;
        _cgi = NULL;
        _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
        _state = WRITING_RESPONSE;
        _responseBuffer = _response.getRawResponse();
        return;
    }

    _state = CGI_RUNNING;
}

void Client::processCgiRead() {
    if (!_cgi || _state != CGI_RUNNING)
        return;

    std::string output;
    if (_cgi->readOutputNonBlocking(output)) {
        _response.setServerConfig(_serverConfig);

        if (_cgi->getExitStatus() > 0) {
            _response.buildErrorResponse(HTTP_BAD_GATEWAY);
            _responseBuffer = _response.getRawResponse();
        }
        else if (_cgi->isOutputInFile()) {
            if (!prepareCgiFileResponse()) {
                _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
                _responseBuffer = _response.getRawResponse();
            }
        }
        else if (output.empty()) {
            _response.buildErrorResponse(HTTP_INTERNAL_SERVER_ERROR);
            _responseBuffer = _response.getRawResponse();
        }
        else {
            size_t headerEnd = output.find("\r\n\r\n");
            size_t sepLen = 4;

            if (headerEnd == std::string::npos) {
                headerEnd = output.find("\n\n");
                sepLen = 2;
            }

            if (headerEnd != std::string::npos) {
                std::string headerPart = output.substr(0, headerEnd);
                std::string bodyPart = output.substr(headerEnd + sepLen);

                std::istringstream iss(headerPart);
                std::string line;
                int statusCode = HTTP_OK;
                bool hasContentType = false;

                while (std::getline(iss, line)) {
                    if (!line.empty() && line[line.length() - 1] == '\r')
                        line = line.substr(0, line.length() - 1);

                    if (line.empty())
                        continue;

                    size_t colonPos = line.find(':');
                    if (colonPos != std::string::npos) {
                        std::string name = Utils::trim(line.substr(0, colonPos));
                        std::string value = Utils::trim(line.substr(colonPos + 1));
                        std::string nameLower = Utils::toLower(name);

                        if (nameLower == "status") {
                            std::istringstream statusStream(value);
                            statusStream >> statusCode;
                            if (!statusStream)
                                statusCode = HTTP_OK;
                        }
                        else if (nameLower == "content-type") {
                            _response.setHeader("Content-Type", value);
                            hasContentType = true;
                        }
                        else {
                            _response.setHeader(name, value);
                        }
                    }
                }

                if (!hasContentType)
                    _response.setHeader("Content-Type", "text/html");

                _response.setStatusCode(statusCode);
                _response.setBody(bodyPart);
            }
            else {
                _response.setStatusCode(HTTP_OK);
                _response.setHeader("Content-Type", "text/html");
                _response.setBody(output);
            }

            _response.setHeader("Connection", "close");
            _response.buildResponse();
            _responseBuffer = _response.getRawResponse();
        }

        _state = WRITING_RESPONSE;
        delete _cgi;
        _cgi = NULL;
    }
}

void Client::handleCgiTimeout() {
    if (_cgi) {
        _cgi->kill();
        delete _cgi;
        _cgi = NULL;
    }
    
    _response.setServerConfig(_serverConfig);
    _response.buildErrorResponse(HTTP_BAD_GATEWAY);
    _state = WRITING_RESPONSE;
    _responseBuffer = _response.getRawResponse();
}