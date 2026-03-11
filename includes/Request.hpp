#ifndef REQUEST_HPP
#define REQUEST_HPP

#include "webserv.hpp"

enum RequestState {
    REQUEST_LINE,
    HEADERS,
    BODY,
    CHUNKED_SIZE,
    CHUNKED_DATA,
    CHUNKED_END,
    COMPLETE,
    ERROR
};

class Request {
private:
    std::string                     _method;
    std::string                     _uri;
    std::string                     _path;
    std::string                     _query;
    std::string                     _version;
    std::map<std::string, std::string> _headers;
    std::string                     _body;
    RequestState                    _state;
    int                             _errorCode;
    std::string                     _rawData;
    size_t                          _contentLength;
    size_t                          _bodyBytesRead;
    bool                            _chunked;
    size_t                          _chunkSize;
    size_t                          _chunkBytesRead;
    size_t                          _maxBodySize;
    bool _bodyInFile;
    std::string _bodyFilePath;
    int _bodyFd;
    size_t _bodySize;

    bool appendBodyChunk(const char* data, size_t len);
    bool switchBodyToFile();
    void cleanupBodyStorage();

    bool parseRequestLine(const std::string& line);
    bool parseHeader(const std::string& line);
    void parseUri();
    bool isValidMethod(const std::string& method) const;
    bool isValidUri(const std::string& uri) const;
    bool isValidVersion(const std::string& version) const;

public:
    Request();
    Request(const Request& other);
    Request& operator=(const Request& other);
    ~Request();

    void appendData(const char* data, size_t len);
    bool parse();
    void reset();
    void setMaxBodySize(size_t size);

    // Getters
    bool isBodyInFile() const;
    const std::string& getBodyFilePath() const;
    size_t getBodySize() const;

    const std::string& getMethod() const;
    const std::string& getUri() const;
    const std::string& getPath() const;
    const std::string& getQuery() const;
    const std::string& getVersion() const;
    const std::map<std::string, std::string>& getHeaders() const;
    std::string getHeader(const std::string& name) const;
    const std::string& getBody() const;
    RequestState getState() const;
    int getErrorCode() const;
    bool isComplete() const;
    bool hasError() const;
    size_t getContentLength() const;
    bool isChunked() const;
};

#endif