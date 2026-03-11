#include "Location.hpp"

Location::Location()
    : _path("/")
    , _root("")
    , _index("index.html")
    , _autoindex(false)
    , _redirect("")
    , _redirectCode(0)
    , _uploadDir("")
    , _uploadEnabled(false)
    , _clientMaxBodySize(1048576) {
    // Don't add default methods - let config decide
}

Location::Location(const Location& other) {
    *this = other;
}

Location& Location::operator=(const Location& other) {
    if (this != &other) {
        _path = other._path;
        _root = other._root;
        _index = other._index;
        _allowedMethods = other._allowedMethods;
        _autoindex = other._autoindex;
        _redirect = other._redirect;
        _redirectCode = other._redirectCode;
        _uploadDir = other._uploadDir;
        _uploadEnabled = other._uploadEnabled;
        _cgiExtensions = other._cgiExtensions;
        _clientMaxBodySize = other._clientMaxBodySize;
    }
    return *this;
}

Location::~Location() {}

void Location::setPath(const std::string& path) {
    _path = path;
}

void Location::setRoot(const std::string& root) {
    _root = root;
}

void Location::setIndex(const std::string& index) {
    _index = index;
}

void Location::addAllowedMethod(const std::string& method) {
    _allowedMethods.insert(method);
}

void Location::setAutoindex(bool autoindex) {
    _autoindex = autoindex;
}

void Location::setRedirect(int code, const std::string& url) {
    _redirectCode = code;
    _redirect = url;
}

void Location::setUploadDir(const std::string& dir) {
    _uploadDir = dir;
}

void Location::setUploadEnabled(bool enabled) {
    _uploadEnabled = enabled;
}

void Location::addCgiExtension(const std::string& ext, const std::string& path) {
    std::string extension = ext;
    if (!extension.empty() && extension[0] != '.') {
        extension = "." + extension;
    }
    _cgiExtensions[extension] = path;
}

void Location::setClientMaxBodySize(size_t size) {
    _clientMaxBodySize = size;
}

const std::string& Location::getPath() const {
    return _path;
}

const std::string& Location::getRoot() const {
    return _root;
}

const std::string& Location::getIndex() const {
    return _index;
}

const std::set<std::string>& Location::getAllowedMethods() const {
    return _allowedMethods;
}

bool Location::getAutoindex() const {
    return _autoindex;
}

const std::string& Location::getRedirect() const {
    return _redirect;
}

int Location::getRedirectCode() const {
    return _redirectCode;
}

const std::string& Location::getUploadDir() const {
    return _uploadDir;
}

bool Location::getUploadEnabled() const {
    return _uploadEnabled;
}

const std::map<std::string, std::string>& Location::getCgiExtensions() const {
    return _cgiExtensions;
}

size_t Location::getClientMaxBodySize() const {
    return _clientMaxBodySize;
}

bool Location::isMethodAllowed(const std::string& method) const {
    // If no methods specified, allow all
    if (_allowedMethods.empty()) {
        return true;
    }
    return _allowedMethods.find(method) != _allowedMethods.end();
}

bool Location::hasCgi(const std::string& extension) const {
    if (extension.empty())
        return false;
    std::string ext = extension;
    if (ext[0] != '.')
        ext = "." + ext;
    return _cgiExtensions.find(ext) != _cgiExtensions.end();
}

std::string Location::getCgiPath(const std::string& extension) const {
    std::string ext = extension;
    if (!ext.empty() && ext[0] != '.')
        ext = "." + ext;
    std::map<std::string, std::string>::const_iterator it = _cgiExtensions.find(ext);
    if (it != _cgiExtensions.end())
        return it->second;
    return "";
}

bool Location::hasRedirect() const {
    return _redirectCode != 0 && !_redirect.empty();
}