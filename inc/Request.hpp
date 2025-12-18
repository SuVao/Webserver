
#pragma once

#include <iostream>
#include <map>

class Request {
private:
    std::string                         _method;
    std::string                         _path;
    std::string                         _version;
    std::map<std::string, std::string>  _headers;
    std::string                         _body;

public:
    void parse(const std::string &raw);
    const std::string& getMethod() const;
    const std::string& getPath() const;
};
