#ifndef LOCATION_HPP
#define LOCATION_HPP

#include "webserv.hpp"

class Location {
private:
    std::string                 _path;
    std::string                 _root;
    std::string                 _index;
    std::set<std::string>       _allowedMethods;
    bool                        _autoindex;
    std::string                 _redirect;
    int                         _redirectCode;
    std::string                 _uploadDir;
    bool                        _uploadEnabled;
    std::map<std::string, std::string> _cgiExtensions;
    size_t                      _clientMaxBodySize;

public:
    Location();
    Location(const Location& other);
    Location& operator=(const Location& other);
    ~Location();

    // Setters
    void setPath(const std::string& path);
    void setRoot(const std::string& root);
    void setIndex(const std::string& index);
    void addAllowedMethod(const std::string& method);
    void setAutoindex(bool autoindex);
    void setRedirect(int code, const std::string& url);
    void setUploadDir(const std::string& dir);
    void setUploadEnabled(bool enabled);
    void addCgiExtension(const std::string& ext, const std::string& path);
    void setClientMaxBodySize(size_t size);

    // Getters
    const std::string& getPath() const;
    const std::string& getRoot() const;
    const std::string& getIndex() const;
    const std::set<std::string>& getAllowedMethods() const;
    bool getAutoindex() const;
    const std::string& getRedirect() const;
    int getRedirectCode() const;
    const std::string& getUploadDir() const;
    bool getUploadEnabled() const;
    const std::map<std::string, std::string>& getCgiExtensions() const;
    size_t getClientMaxBodySize() const;

    // Methods
    bool isMethodAllowed(const std::string& method) const;
    bool hasCgi(const std::string& extension) const;
    std::string getCgiPath(const std::string& extension) const;
    bool hasRedirect() const;
};

#endif