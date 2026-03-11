#ifndef UTILS_HPP
#define UTILS_HPP

#include "webserv.hpp"

namespace Utils {
    std::string trim(const std::string& str);
    std::string toLower(const std::string& str);
    std::string toUpper(const std::string& str);
    std::vector<std::string> split(const std::string& str, char delimiter);
    std::vector<std::string> split(const std::string& str, const std::string& delimiter);
    int stringToInt(const std::string& str);
    std::string intToString(int num);
    size_t stringToSizeT(const std::string& str);
    bool fileExists(const std::string& path);
    bool isDirectory(const std::string& path);
    bool isReadable(const std::string& path);
    std::string getFileExtension(const std::string& path);
    std::string readFile(const std::string& path);
    bool writeFile(const std::string& path, const std::string& content);
    bool deleteFile(const std::string& path);
    std::string getCurrentTime();
    std::string urlDecode(const std::string& str);
    std::string urlEncode(const std::string& str);
    bool setNonBlocking(int fd);
    std::string generateDirectoryListing(const std::string& path, const std::string& uri);
    size_t hexToDecimal(const std::string& hex);
    bool startsWith(const std::string& str, const std::string& prefix);
    bool endsWith(const std::string& str, const std::string& suffix);
    std::string normalizePath(const std::string& path);
}

#endif