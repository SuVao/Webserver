#include "Utils.hpp"

namespace Utils {

std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, last - first + 1);
}

std::string toLower(const std::string& str) {
    std::string result = str;
    for (size_t i = 0; i < result.length(); ++i) {
        result[i] = std::tolower(static_cast<unsigned char>(result[i]));
    }
    return result;
}

std::string toUpper(const std::string& str) {
    std::string result = str;
    for (size_t i = 0; i < result.length(); ++i) {
        result[i] = std::toupper(static_cast<unsigned char>(result[i]));
    }
    return result;
}

std::vector<std::string> split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::istringstream iss(str);
    std::string token;
    while (std::getline(iss, token, delimiter)) {
        if (!token.empty())
            tokens.push_back(token);
    }
    return tokens;
}

std::vector<std::string> split(const std::string& str, const std::string& delimiter) {
    std::vector<std::string> tokens;
    size_t start = 0;
    size_t end = str.find(delimiter);
    
    while (end != std::string::npos) {
        std::string token = str.substr(start, end - start);
        if (!token.empty())
            tokens.push_back(token);
        start = end + delimiter.length();
        end = str.find(delimiter, start);
    }
    
    std::string token = str.substr(start);
    if (!token.empty())
        tokens.push_back(token);
    
    return tokens;
}

int stringToInt(const std::string& str) {
    std::istringstream iss(str);
    int result;
    iss >> result;
    return result;
}

std::string intToString(int num) {
    std::ostringstream oss;
    oss << num;
    return oss.str();
}

size_t stringToSizeT(const std::string& str) {
    std::istringstream iss(str);
    size_t result;
    iss >> result;
    return result;
}

bool fileExists(const std::string& path) {
    struct stat st;
    return (stat(path.c_str(), &st) == 0);
}

bool isDirectory(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0)
        return false;
    return S_ISDIR(st.st_mode);
}

bool isReadable(const std::string& path) {
    return (access(path.c_str(), R_OK) == 0);
}

std::string getFileExtension(const std::string& path) {
    size_t pos = path.rfind('.');
    if (pos == std::string::npos)
        return "";
    return path.substr(pos);
}

std::string readFile(const std::string& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file.is_open())
        return "";
    
    std::ostringstream oss;
    oss << file.rdbuf();
    return oss.str();
}

bool writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path.c_str(), std::ios::binary);
    if (!file.is_open())
        return false;
    file.write(content.c_str(), content.size());
    return file.good();
}

bool deleteFile(const std::string& path) {
    return (std::remove(path.c_str()) == 0);
}

std::string getCurrentTime() {
    time_t now = time(0);
    struct tm* gmt = gmtime(&now);
    char buf[100];
    strftime(buf, sizeof(buf), "%a, %d %b %Y %H:%M:%S GMT", gmt);
    return std::string(buf);
}

std::string urlDecode(const std::string& str) {
    std::string result;
    for (size_t i = 0; i < str.length(); ++i) {
        if (str[i] == '%' && i + 2 < str.length()) {
            std::string hex = str.substr(i + 1, 2);
            char c = static_cast<char>(hexToDecimal(hex));
            result += c;
            i += 2;
        }
        else if (str[i] == '+') {
            result += ' ';
        }
        else {
            result += str[i];
        }
    }
    return result;
}

std::string urlEncode(const std::string& str) {
    std::ostringstream oss;
    for (size_t i = 0; i < str.length(); ++i) {
        unsigned char c = str[i];
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            oss << c;
        }
        else {
            oss << '%' << std::hex << std::uppercase << (int)c;
        }
    }
    return oss.str();
}

bool setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1)
        return false;
    return (fcntl(fd, F_SETFL, flags | O_NONBLOCK) != -1);
}

std::string generateDirectoryListing(const std::string& path, const std::string& uri) {
    DIR* dir = opendir(path.c_str());
    if (!dir)
        return "";
    
    std::ostringstream oss;
    oss << "<!DOCTYPE html>\n<html>\n<head>\n";
    oss << "<title>Index of " << uri << "</title>\n";
    oss << "<style>body{font-family:monospace;padding:20px;}"
        << "a{color:#0066cc;text-decoration:none;}"
        << "a:hover{text-decoration:underline;}"
        << "table{border-collapse:collapse;}"
        << "th,td{padding:8px 16px;text-align:left;}</style>\n";
    oss << "</head>\n<body>\n";
    oss << "<h1>Index of " << uri << "</h1>\n";
    oss << "<hr>\n<table>\n";
    oss << "<tr><th>Name</th><th>Size</th><th>Last Modified</th></tr>\n";
    
    if (uri != "/") {
        oss << "<tr><td><a href=\"../\">../</a></td><td>-</td><td>-</td></tr>\n";
    }
    
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL) {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;
        
        std::string fullPath = path + "/" + name;
        struct stat st;
        if (stat(fullPath.c_str(), &st) != 0)
            continue;
        
        bool isDir = S_ISDIR(st.st_mode);
        std::string displayName = name + (isDir ? "/" : "");
        std::string href = name + (isDir ? "/" : "");
        
        char timeBuf[64];
        strftime(timeBuf, sizeof(timeBuf), "%Y-%m-%d %H:%M:%S", localtime(&st.st_mtime));
        
        oss << "<tr><td><a href=\"" << href << "\">" << displayName << "</a></td>";
        if (isDir) {
            oss << "<td>-</td>";
        }
        else {
            oss << "<td>" << st.st_size << "</td>";
        }
        oss << "<td>" << timeBuf << "</td></tr>\n";
    }
    
    oss << "</table>\n<hr>\n</body>\n</html>\n";
    closedir(dir);
    return oss.str();
}

size_t hexToDecimal(const std::string& hex) {
    size_t result = 0;
    std::istringstream iss(hex);
    iss >> std::hex >> result;
    return result;
}

bool startsWith(const std::string& str, const std::string& prefix) {
    if (prefix.size() > str.size())
        return false;
    return str.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::string& str, const std::string& suffix) {
    if (suffix.size() > str.size())
        return false;
    return str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string normalizePath(const std::string& path) {
    if (path.empty())
        return "/";
    
    // Remember if path had trailing slash
    bool hasTrailingSlash = path[path.length() - 1] == '/';
    
    std::vector<std::string> parts;
    std::vector<std::string> segments = split(path, '/');
    
    for (size_t i = 0; i < segments.size(); ++i) {
        if (segments[i] == "..") {
            if (!parts.empty())
                parts.pop_back();
        }
        else if (segments[i] != "." && !segments[i].empty()) {
            parts.push_back(segments[i]);
        }
    }
    
    std::string result = "/";
    for (size_t i = 0; i < parts.size(); ++i) {
        result += parts[i];
        if (i < parts.size() - 1)
            result += "/";
    }
    
    // Preserve trailing slash for directories
    if (hasTrailingSlash && result.length() > 1) {
        result += "/";
    }
    
    return result;
}

} // namespace Utils