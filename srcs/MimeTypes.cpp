#include "MimeTypes.hpp"
#include "Utils.hpp"

std::map<std::string, std::string> MimeTypes::_types;
bool MimeTypes::_initialized = false;

void MimeTypes::initialize() {
    if (_initialized)
        return;
    
    _types[".html"] = "text/html";
    _types[".htm"] = "text/html";
    _types[".css"] = "text/css";
    _types[".js"] = "application/javascript";
    _types[".json"] = "application/json";
    _types[".xml"] = "application/xml";
    _types[".txt"] = "text/plain";
    _types[".csv"] = "text/csv";
    
    _types[".jpg"] = "image/jpeg";
    _types[".jpeg"] = "image/jpeg";
    _types[".png"] = "image/png";
    _types[".gif"] = "image/gif";
    _types[".bmp"] = "image/bmp";
    _types[".ico"] = "image/x-icon";
    _types[".svg"] = "image/svg+xml";
    _types[".webp"] = "image/webp";
    
    _types[".mp3"] = "audio/mpeg";
    _types[".wav"] = "audio/wav";
    _types[".ogg"] = "audio/ogg";
    
    _types[".mp4"] = "video/mp4";
    _types[".webm"] = "video/webm";
    _types[".avi"] = "video/x-msvideo";
    
    _types[".pdf"] = "application/pdf";
    _types[".zip"] = "application/zip";
    _types[".gz"] = "application/gzip";
    _types[".tar"] = "application/x-tar";
    
    _types[".woff"] = "font/woff";
    _types[".woff2"] = "font/woff2";
    _types[".ttf"] = "font/ttf";
    _types[".otf"] = "font/otf";
    
    _initialized = true;
}

std::string MimeTypes::getMimeType(const std::string& extension) {
    initialize();
    
    std::string ext = extension;
    if (!ext.empty() && ext[0] != '.')
        ext = "." + ext;
    
    for (size_t i = 0; i < ext.length(); ++i)
        ext[i] = std::tolower(static_cast<unsigned char>(ext[i]));
    
    std::map<std::string, std::string>::const_iterator it = _types.find(ext);
    if (it != _types.end())
        return it->second;
    
    return "application/octet-stream";
}

std::string MimeTypes::getMimeTypeForFile(const std::string& filename) {
    std::string ext = Utils::getFileExtension(filename);
    return getMimeType(ext);
}