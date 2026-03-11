#include "Request.hpp"
#include "Utils.hpp"

Request::Request()
    : _state(REQUEST_LINE)
    , _errorCode(0)
    , _contentLength(0)
    , _bodyBytesRead(0)
    , _chunked(false)
    , _chunkSize(0)
    , _chunkBytesRead(0)
    , _maxBodySize(1048576)
    , _bodyInFile(false)
    , _bodyFilePath("")
    , _bodyFd(-1)
    , _bodySize(0) {
}

Request::Request(const Request& other)
    : _method(other._method)
    , _uri(other._uri)
    , _path(other._path)
    , _query(other._query)
    , _version(other._version)
    , _headers(other._headers)
    , _body(other._body)
    , _state(other._state)
    , _errorCode(other._errorCode)
    , _rawData(other._rawData)
    , _contentLength(other._contentLength)
    , _bodyBytesRead(other._bodyBytesRead)
    , _chunked(other._chunked)
    , _chunkSize(other._chunkSize)
    , _chunkBytesRead(other._chunkBytesRead)
    , _maxBodySize(other._maxBodySize)
    , _bodyInFile(false)
    , _bodyFilePath("")
    , _bodyFd(-1)
    , _bodySize(other._bodySize) {
}

Request& Request::operator=(const Request& other) {
    if (this != &other) {
        cleanupBodyStorage();

        _method = other._method;
        _uri = other._uri;
        _path = other._path;
        _query = other._query;
        _version = other._version;
        _headers = other._headers;
        _body = other._body;
        _state = other._state;
        _errorCode = other._errorCode;
        _rawData = other._rawData;
        _contentLength = other._contentLength;
        _bodyBytesRead = other._bodyBytesRead;
        _chunked = other._chunked;
        _chunkSize = other._chunkSize;
        _chunkBytesRead = other._chunkBytesRead;
        _maxBodySize = other._maxBodySize;

        _bodyInFile = false;
        _bodyFilePath.clear();
        _bodyFd = -1;
        _bodySize = other._bodySize;
    }
    return *this;
}

Request::~Request() {
    cleanupBodyStorage();
}

static std::string requestTempFilePath() {
    static int counter = 0;
    return ".webserv_req_" + Utils::intToString(static_cast<int>(time(NULL)))
        + "_" + Utils::intToString(counter++);
}

bool Request::switchBodyToFile() {
    if (_bodyInFile)
        return true;

    _bodyFilePath = requestTempFilePath();
    _bodyFd = open(_bodyFilePath.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (_bodyFd == -1) {
        _errorCode = HTTP_INTERNAL_SERVER_ERROR;
        _state = ERROR;
        return false;
    }

    if (!_body.empty()) {
        ssize_t written = write(_bodyFd, _body.data(), _body.size());
        if (written != static_cast<ssize_t>(_body.size())) {
            ::close(_bodyFd);
            _bodyFd = -1;
            Utils::deleteFile(_bodyFilePath);
            _bodyFilePath.clear();
            _errorCode = HTTP_INTERNAL_SERVER_ERROR;
            _state = ERROR;
            return false;
        }
        _body.clear();
    }

    _bodyInFile = true;
    return true;
}

bool Request::appendBodyChunk(const char* data, size_t len) {
    const size_t MEMORY_LIMIT = 1024 * 1024;

    if (len == 0)
        return true;

    if (!_bodyInFile && _bodySize + len <= MEMORY_LIMIT) {
        _body.append(data, len);
        _bodySize += len;
        return true;
    }

    if (!_bodyInFile && !switchBodyToFile())
        return false;

    if (_bodyFd == -1) {
        _bodyFd = open(_bodyFilePath.c_str(), O_WRONLY | O_APPEND, 0644);
        if (_bodyFd == -1) {
            _errorCode = HTTP_INTERNAL_SERVER_ERROR;
            _state = ERROR;
            return false;
        }
    }

    ssize_t written = write(_bodyFd, data, len);
    if (written != static_cast<ssize_t>(len)) {
        _errorCode = HTTP_INTERNAL_SERVER_ERROR;
        _state = ERROR;
        return false;
    }

    _bodySize += len;
    return true;
}

void Request::cleanupBodyStorage() {
    if (_bodyFd != -1) {
        ::close(_bodyFd);
        _bodyFd = -1;
    }
    if (_bodyInFile && !_bodyFilePath.empty()) {
        Utils::deleteFile(_bodyFilePath);
    }
    _bodyInFile = false;
    _bodyFilePath.clear();
    _bodySize = 0;
}

bool Request::isBodyInFile() const {
    return _bodyInFile;
}

const std::string& Request::getBodyFilePath() const {
    return _bodyFilePath;
}

size_t Request::getBodySize() const {
    return _bodySize;
}

bool Request::parse() {
    while (_state != COMPLETE && _state != ERROR) {
        if (_state == REQUEST_LINE) {
            size_t pos = _rawData.find("\r\n");
            if (pos == std::string::npos)
                return false;
            
            std::string line = _rawData.substr(0, pos);
            _rawData.erase(0, pos + 2);
            
            if (!parseRequestLine(line)) {
                _state = ERROR;
                return true;
            }
            _state = HEADERS;
        }
        else if (_state == HEADERS) {
            size_t pos = _rawData.find("\r\n");
            if (pos == std::string::npos)
                return false;
            
            std::string line = _rawData.substr(0, pos);
            _rawData.erase(0, pos + 2);
            
            if (line.empty()) {
                std::string transferEncoding = getHeader("Transfer-Encoding");
                if (Utils::toLower(transferEncoding).find("chunked") != std::string::npos) {
                    _chunked = true;
                    _state = CHUNKED_SIZE;
                }
                else {
                    std::string contentLengthStr = getHeader("Content-Length");
                    if (!contentLengthStr.empty()) {
                        _contentLength = Utils::stringToSizeT(contentLengthStr);
                        if (_contentLength > _maxBodySize) {
                            _errorCode = HTTP_PAYLOAD_TOO_LARGE;
                            _state = ERROR;
                            return true;
                        }
                        if (_contentLength > 0)
                            _state = BODY;
                        else
                            _state = COMPLETE;
                    }
                    else {
                        _state = COMPLETE;
                    }
                }
            }
            else {
                if (!parseHeader(line)) {
                    _state = ERROR;
                    return true;
                }
            }
        }
        else if (_state == BODY) {
            size_t bytesToRead = _contentLength - _bodyBytesRead;
            if (_rawData.size() < bytesToRead)
                bytesToRead = _rawData.size();
            if (!appendBodyChunk(_rawData.data(), bytesToRead))
                return true;

            _rawData.erase(0, bytesToRead);
            _bodyBytesRead += bytesToRead;
            
            if (_bodyBytesRead >= _contentLength) {
                _state = COMPLETE;
            }
            else {
                return false;
            }
        }
        else if (_state == CHUNKED_SIZE) {
            size_t pos = _rawData.find("\r\n");
            if (pos == std::string::npos)
                return false;
            
            std::string sizeLine = _rawData.substr(0, pos);
            _rawData.erase(0, pos + 2);
            
            size_t semicolonPos = sizeLine.find(';');
            if (semicolonPos != std::string::npos)
                sizeLine = sizeLine.substr(0, semicolonPos);
            
            _chunkSize = Utils::hexToDecimal(sizeLine);
            _chunkBytesRead = 0;
            
            if (_chunkSize == 0) {
                _state = CHUNKED_END;
            }
            else {
                if (_bodySize + _chunkSize > _maxBodySize) {
                    _errorCode = HTTP_PAYLOAD_TOO_LARGE;
                    _state = ERROR;
                    return true;
                }
                _state = CHUNKED_DATA;
            }
        }
        else if (_state == CHUNKED_DATA) {
            size_t bytesToRead = _chunkSize - _chunkBytesRead;
            if (_rawData.size() < bytesToRead)
                bytesToRead = _rawData.size();
            
            if (!appendBodyChunk(_rawData.data(), bytesToRead))
                return true;
            _rawData.erase(0, bytesToRead);
            _chunkBytesRead += bytesToRead;
            
            if (_chunkBytesRead >= _chunkSize) {
                if (_rawData.size() < 2)
                    return false;
                _rawData.erase(0, 2); // Remove trailing \r\n
                _state = CHUNKED_SIZE;
            }
            else {
                return false;
            }
        }
        else if (_state == CHUNKED_END) {
            size_t pos = _rawData.find("\r\n");
            if (pos == std::string::npos)
                return false;
            _rawData.erase(0, pos + 2);
            _state = COMPLETE;
        }
    }
    return true;
}

bool Request::parseRequestLine(const std::string& line) {
    std::vector<std::string> parts = Utils::split(line, ' ');
    if (parts.size() != 3) {
        _errorCode = HTTP_BAD_REQUEST;
        return false;
    }
    
    _method = parts[0];
    _uri = parts[1];
    _version = parts[2];
    
    if (!isValidMethod(_method)) {
        _errorCode = HTTP_METHOD_NOT_ALLOWED;
        return false;
    }
    
    if (!isValidUri(_uri)) {
        _errorCode = HTTP_BAD_REQUEST;
        return false;
    }
    
    if (!isValidVersion(_version)) {
        _errorCode = HTTP_BAD_REQUEST;
        return false;
    }
    
    parseUri();
    return true;
}

bool Request::parseHeader(const std::string& line) {
    size_t pos = line.find(':');
    if (pos == std::string::npos) {
        _errorCode = HTTP_BAD_REQUEST;
        return false;
    }
    
    std::string name = Utils::trim(line.substr(0, pos));
    std::string value = Utils::trim(line.substr(pos + 1));
    
    if (name.empty()) {
        _errorCode = HTTP_BAD_REQUEST;
        return false;
    }
    
    _headers[Utils::toLower(name)] = value;
    return true;
}

void Request::parseUri() {
    _path = Utils::urlDecode(_uri);
    
    size_t queryPos = _path.find('?');
    if (queryPos != std::string::npos) {
        _query = _path.substr(queryPos + 1);
        _path = _path.substr(0, queryPos);
    }
    
    _path = Utils::normalizePath(_path);
}

bool Request::isValidMethod(const std::string& method) const {
    return method == "GET" || method == "POST" || method == "DELETE" ||
           method == "HEAD" || method == "PUT" || method == "OPTIONS";
}

bool Request::isValidUri(const std::string& uri) const {
    if (uri.empty() || uri[0] != '/')
        return false;
    if (uri.length() > 8192)
        return false;
    return true;
}

bool Request::isValidVersion(const std::string& version) const {
    return version == "HTTP/1.0" || version == "HTTP/1.1";
}

void Request::reset() {
    cleanupBodyStorage();
    _method.clear();
    _uri.clear();
    _path.clear();
    _query.clear();
    _version.clear();
    _headers.clear();
    _body.clear();
    _state = REQUEST_LINE;
    _errorCode = 0;
    _rawData.clear();
    _contentLength = 0;
    _bodyBytesRead = 0;
    _chunked = false;
    _chunkSize = 0;
    _chunkBytesRead = 0;
}

void Request::appendData(const char* data, size_t len) {
    _rawData.append(data, len);
}

void Request::setMaxBodySize(size_t size) {
    _maxBodySize = size;
}

const std::string& Request::getMethod() const {
    return _method;
}

const std::string& Request::getUri() const {
    return _uri;
}

const std::string& Request::getPath() const {
    return _path;
}

const std::string& Request::getQuery() const {
    return _query;
}

const std::string& Request::getVersion() const {
    return _version;
}

const std::map<std::string, std::string>& Request::getHeaders() const {
    return _headers;
}

std::string Request::getHeader(const std::string& name) const {
    std::map<std::string, std::string>::const_iterator it = _headers.find(Utils::toLower(name));
    if (it != _headers.end())
        return it->second;
    return "";
}

const std::string& Request::getBody() const {
    return _body;
}

RequestState Request::getState() const {
    return _state;
}

int Request::getErrorCode() const {
    return _errorCode;
}

bool Request::isComplete() const {
    return _state == COMPLETE;
}

bool Request::hasError() const {
    return _state == ERROR;
}

size_t Request::getContentLength() const {
    return _contentLength;
}

bool Request::isChunked() const {
    return _chunked;
}