#ifndef CGI_HPP
#define CGI_HPP

#include "webserv.hpp"
#include "Request.hpp"
#include "ServerConfig.hpp"

class CGI {
private:
    std::string                     _cgiPath;
    std::string                     _scriptPath;
    std::string                     _pathInfo;
    const Request*                  _request;
    const ServerConfig*             _serverConfig;
    const Location*                 _location;
    std::map<std::string, std::string> _env;
    std::string                     _output;
    int                             _exitStatus;
    pid_t                           _pid;
    int                             _pipeFdIn[2];
    int                             _pipeFdOut[2];
    bool                            _running;
    time_t                          _startTime;
    size_t                          _bodyBytesWritten;
    bool                            _inputClosed;
    std::string                     _inputBuffer;
    int                             _requestBodyFd;
    bool                            _outputInFile;
    std::string                     _outputFilePath;
    int                             _outputFd;
    size_t                          _outputSize;

    bool fillInputBufferFromRequestFile();
    bool appendOutputChunk(const char* data, size_t len);

    void setupEnvironment();
    char** createEnvArray() const;
    char** createArgArray() const;
    void freeArray(char** arr) const;

public:
    CGI();
    CGI(const CGI& other);
    CGI& operator=(const CGI& other);
    ~CGI();

    void setCgiPath(const std::string& path);
    void setScriptPath(const std::string& path);
    void setPathInfo(const std::string& pathInfo);
    void setRequest(const Request* request);
    void setServerConfig(const ServerConfig* config);
    void setLocation(const Location* location);

    bool execute();
    bool isRunning() const;
    bool checkTimeout();
    bool readOutput(std::string& output);
    int getExitStatus() const;
    pid_t getPid() const;
    int getOutputFd() const;
    int getInputFd() const;
    void writeBody();
    void closePipes();
    void kill();

	bool readOutputNonBlocking(std::string& output);

    bool hasInputToWrite() const;
    bool writeBodyChunk();
    bool isInputClosed() const;

    bool isOutputInFile() const;
    const std::string& getOutputFilePath() const;
    size_t getOutputSize() const;
};

#endif