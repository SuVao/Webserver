#pragma once

#include <iostream>
#include "Request.hpp"

class CGI {
private:
    std::string _script;
    std::string _interpreter;

public:
    CGI(const std::string &script, const std::string &interpreter);
    std::string execute(const Request &req);
};
