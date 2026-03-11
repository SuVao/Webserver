#ifndef MIMETYPES_HPP
#define MIMETYPES_HPP

#include "webserv.hpp"

class MimeTypes {
private:
    static std::map<std::string, std::string> _types;
    static bool _initialized;

    static void initialize();

public:
    static std::string getMimeType(const std::string& extension);
    static std::string getMimeTypeForFile(const std::string& filename);
};

#endif