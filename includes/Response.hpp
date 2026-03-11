#ifndef RESPONSE_HPP
#define RESPONSE_HPP

#include "webserv.hpp"
#include "Request.hpp"
#include "ServerConfig.hpp"
#include "MimeTypes.hpp"

class Response {
private:
    int                             _statusCode;
    std::string                     _statusMessage;
    std::map<std::string, std::string> _headers;
    std::string                     _body;
    std::string                     _rawResponse;
    bool                            _built;
    const ServerConfig*             _serverConfig;
    const Location*                 _location;

    void setStatusMessage();
    void buildDefaultErrorPage();
    void buildDirectoryListing(const std::string& path, const std::string& uri);

public:
    Response();
    Response(const Response& other);
    Response& operator=(const Response& other);
    ~Response();

    void setStatusCode(int code);
    void setHeader(const std::string& name, const std::string& value);
    void setBody(const std::string& body);
    void setServerConfig(const ServerConfig* config);
    void setLocation(const Location* location);

    void buildResponse();
    void buildErrorResponse(int code);
    void buildRedirectResponse(int code, const std::string& location);

    const std::string& getRawResponse() const;
    int getStatusCode() const;
    bool isBuilt() const;
    void reset();

    static std::string getStatusText(int code);
};

#endif