#include "CGI.hpp"
#include "Utils.hpp"

CGI::CGI()
    : _request(NULL)
    , _serverConfig(NULL)
    , _location(NULL)
    , _exitStatus(-1)
    , _pid(-1)
    , _running(false)
    , _startTime(0)
    , _bodyBytesWritten(0)
    , _inputClosed(false)
    , _inputBuffer("")
    , _requestBodyFd(-1)
    , _outputInFile(false)
    , _outputFilePath("")
    , _outputFd(-1)
    , _outputSize(0) {
    _pipeFdIn[0] = -1;
    _pipeFdIn[1] = -1;
    _pipeFdOut[0] = -1;
    _pipeFdOut[1] = -1;
}

CGI::CGI(const CGI& other) {
    *this = other;
}

CGI& CGI::operator=(const CGI& other) {
    if (this != &other) {
        _cgiPath = other._cgiPath;
        _scriptPath = other._scriptPath;
        _pathInfo = other._pathInfo;
        _request = other._request;
        _serverConfig = other._serverConfig;
        _location = other._location;
        _env = other._env;
        _output = other._output;
        _exitStatus = other._exitStatus;
        _pid = other._pid;
        _running = other._running;
        _startTime = other._startTime;
        _bodyBytesWritten = other._bodyBytesWritten;
        _inputClosed = other._inputClosed;
        _pipeFdIn[0] = other._pipeFdIn[0];
        _pipeFdIn[1] = other._pipeFdIn[1];
        _pipeFdOut[0] = other._pipeFdOut[0];
        _pipeFdOut[1] = other._pipeFdOut[1];
    }
    return *this;
}

CGI::~CGI() {
    if (_requestBodyFd != -1) {
        ::close(_requestBodyFd);
        _requestBodyFd = -1;
    }
    if (_outputFd != -1) {
        ::close(_outputFd);
        _outputFd = -1;
    }
    if (_pid > 0 && !_running)
        waitpid(_pid, NULL, WNOHANG);
    closePipes();
}

static std::string cgiTempFilePath() {
    static int counter = 0;
    return ".webserv_cgi_" + Utils::intToString(static_cast<int>(time(NULL)))
        + "_" + Utils::intToString(counter++);
}

void CGI::setCgiPath(const std::string& path) {
    _cgiPath = path;
}

void CGI::setScriptPath(const std::string& path) {
    _scriptPath = path;
}

/* void CGI::setPathInfo(const std::string& pathInfo) {
    _pathInfo = pathInfo;
} */

void CGI::setRequest(const Request* request) {
    _request = request;
}

void CGI::setServerConfig(const ServerConfig* config) {
    _serverConfig = config;
}

void CGI::setLocation(const Location* location) {
    _location = location;
}


bool CGI::fillInputBufferFromRequestFile() {
    if (!_request || !_request->isBodyInFile())
        return false;

    if (_requestBodyFd == -1) {
        _requestBodyFd = open(_request->getBodyFilePath().c_str(), O_RDONLY);
        if (_requestBodyFd == -1)
            return false;
    }

    char buf[65536];
    ssize_t bytesRead = read(_requestBodyFd, buf, sizeof(buf));
    if (bytesRead > 0) {
        _inputBuffer.assign(buf, bytesRead);
        return true;
    }

    if (bytesRead == 0) {
        ::close(_requestBodyFd);
        _requestBodyFd = -1;
    }
    return false;
}

bool CGI::appendOutputChunk(const char* data, size_t len) {
    const size_t MEMORY_LIMIT = 1024 * 1024;

    if (len == 0)
        return true;

    if (!_outputInFile && _outputSize + len <= MEMORY_LIMIT) {
        _output.append(data, len);
        _outputSize += len;
        return true;
    }

    if (!_outputInFile) {
        _outputFilePath = cgiTempFilePath();
        _outputFd = open(_outputFilePath.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0644);
        if (_outputFd == -1)
            return false;

        if (!_output.empty()) {
            ssize_t written = write(_outputFd, _output.data(), _output.size());
            if (written != static_cast<ssize_t>(_output.size()))
                return false;
            _output.clear();
        }
        _outputInFile = true;
    }

    if (_outputFd == -1)
        return false;

    ssize_t written = write(_outputFd, data, len);
    if (written != static_cast<ssize_t>(len))
        return false;

    _outputSize += len;
    return true;
}

bool CGI::isOutputInFile() const {
    return _outputInFile;
}

const std::string& CGI::getOutputFilePath() const {
    return _outputFilePath;
}

size_t CGI::getOutputSize() const {
    return _outputSize;
}

void CGI::setupEnvironment() {
    _env.clear();

    if (!_request || !_serverConfig)
        return;

    _env["GATEWAY_INTERFACE"] = "CGI/1.1";
    _env["SERVER_PROTOCOL"] = "HTTP/1.1";
    _env["SERVER_SOFTWARE"] = "webserv/1.0";
    _env["SERVER_NAME"] = _serverConfig->getHost();
    _env["SERVER_PORT"] = Utils::intToString(_serverConfig->getPort());

    _env["REQUEST_METHOD"] = _request->getMethod();
    
    std::string requestPath = _request->getPath();

    _env["REQUEST_URI"] = _request->getUri();
    _env["QUERY_STRING"] = _request->getQuery();
    _env["SCRIPT_NAME"] = requestPath;
    _env["SCRIPT_FILENAME"] = _scriptPath;
    _env["PATH_INFO"] = requestPath;
    _env["PATH_TRANSLATED"] = _scriptPath;

    _env["CONTENT_TYPE"] = _request->getHeader("Content-Type");
    _env["CONTENT_LENGTH"] = Utils::intToString(_request->getBodySize());

    const std::map<std::string, std::string>& headers = _request->getHeaders();
    std::map<std::string, std::string>::const_iterator it;
    for (it = headers.begin(); it != headers.end(); ++it) {
        std::string name = "HTTP_" + Utils::toUpper(it->first);
        for (size_t i = 0; i < name.length(); ++i) {
            if (name[i] == '-')
                name[i] = '_';
        }
        _env[name] = it->second;
    }

    _env["REDIRECT_STATUS"] = "200";
    _env.erase("HTTP_TRANSFER_ENCODING");
}

char** CGI::createEnvArray() const {
    char** envArray = new char*[_env.size() + 1];

    size_t i = 0;
    std::map<std::string, std::string>::const_iterator it;
    for (it = _env.begin(); it != _env.end(); ++it) {
        std::string entry = it->first + "=" + it->second;
        envArray[i] = new char[entry.length() + 1];
        std::strcpy(envArray[i], entry.c_str());
        ++i;
    }
    envArray[i] = NULL;

    return envArray;
}

void CGI::freeArray(char** arr) const {
    if (!arr)
        return;
    for (size_t i = 0; arr[i] != NULL; ++i)
        delete[] arr[i];
    delete[] arr;
}

bool CGI::execute() {
    if (!_request || !_serverConfig || _cgiPath.empty() || _scriptPath.empty()) {
        std::cerr << "[CGI] invalid CGI state" << std::endl;
        return false;
    }

    _output.clear();
    _exitStatus = -1;
    _bodyBytesWritten = 0;
    _inputClosed = false;

    char cwdBuf[4096];
    if (getcwd(cwdBuf, sizeof(cwdBuf)) == NULL) {
        std::cerr << "[CGI] getcwd failed" << std::endl;
        return false;
    }
    std::string cwd = cwdBuf;

    std::string absoluteScriptPath;
    if (_scriptPath[0] == '/')
        absoluteScriptPath = _scriptPath;
    else
        absoluteScriptPath = cwd + "/" + _scriptPath;

    std::string absoluteCgiPath;
    if (_cgiPath[0] == '/')
        absoluteCgiPath = _cgiPath;
    else
        absoluteCgiPath = cwd + "/" + _cgiPath;

            // Set correct PATH_INFO
    _pathInfo = _request->getPath();
    setupEnvironment();
    _env["SCRIPT_FILENAME"] = absoluteScriptPath;
    _env["PATH_TRANSLATED"] = absoluteScriptPath;

    std::cout << "[CGI] interpreter=" << absoluteCgiPath
              << " script=" << absoluteScriptPath << std::endl;

    if (pipe(_pipeFdIn) == -1) {
        std::cerr << "[CGI] pipe(in) failed" << std::endl;
        return false;
    }

    if (pipe(_pipeFdOut) == -1) {
        std::cerr << "[CGI] pipe(out) failed" << std::endl;
        ::close(_pipeFdIn[0]);
        ::close(_pipeFdIn[1]);
        _pipeFdIn[0] = -1;
        _pipeFdIn[1] = -1;
        return false;
    }

    _pid = fork();
    if (_pid == -1) {
        std::cerr << "[CGI] fork failed" << std::endl;
        closePipes();
        return false;
    }

    if (_pid == 0) {
        ::close(_pipeFdIn[1]);
        ::close(_pipeFdOut[0]);

        if (dup2(_pipeFdIn[0], STDIN_FILENO) == -1)
            _exit(1);
        if (dup2(_pipeFdOut[1], STDOUT_FILENO) == -1)
            _exit(1);

        ::close(_pipeFdIn[0]);
        ::close(_pipeFdOut[1]);

        size_t lastSlash = absoluteScriptPath.rfind('/');
        if (lastSlash != std::string::npos) {
            std::string scriptDir = absoluteScriptPath.substr(0, lastSlash);
            if (!scriptDir.empty())
                chdir(scriptDir.c_str());
        }

        char* args[3];
        args[0] = const_cast<char*>(absoluteCgiPath.c_str());
        args[1] = const_cast<char*>(absoluteScriptPath.c_str());
        args[2] = NULL;

        char** envArray = createEnvArray();
        execve(absoluteCgiPath.c_str(), args, envArray);
        freeArray(envArray);
        _exit(1);
    }

    ::close(_pipeFdIn[0]);
    ::close(_pipeFdOut[1]);
    _pipeFdIn[0] = -1;
    _pipeFdOut[1] = -1;

    if (!Utils::setNonBlocking(_pipeFdIn[1]) || !Utils::setNonBlocking(_pipeFdOut[0])) {
        ::kill(_pid, SIGKILL);
        waitpid(_pid, NULL, 0);
        closePipes();
        _pid = -1;
        return false;
    }

   if (_request->getBodySize() == 0) {
        ::close(_pipeFdIn[1]);
        _pipeFdIn[1] = -1;
        _inputClosed = true;
    }

    _running = true;
    _startTime = time(NULL);
    return true;
}

void CGI::writeBody() {
    writeBodyChunk();
}

bool CGI::hasInputToWrite() const {
    return (_pipeFdIn[1] != -1 && !_inputClosed && _request &&
            _bodyBytesWritten < _request->getBodySize());
}

bool CGI::writeBodyChunk() {
    if (_pipeFdIn[1] == -1 || _inputClosed || !_request)
        return true;

    if (_request->isBodyInFile()) {
        if (_inputBuffer.empty() && !fillInputBufferFromRequestFile()) {
            ::close(_pipeFdIn[1]);
            _pipeFdIn[1] = -1;
            _inputClosed = true;
            return true;
        }

        if (_inputBuffer.empty())
            return false;

        ssize_t written = write(_pipeFdIn[1], _inputBuffer.data(), _inputBuffer.size());
        if (written > 0) {
            _inputBuffer.erase(0, written);
            _bodyBytesWritten += static_cast<size_t>(written);
        }
        if (written < 0)
            return false;

        if (_requestBodyFd == -1 && _inputBuffer.empty()) {
            ::close(_pipeFdIn[1]);
            _pipeFdIn[1] = -1;
            _inputClosed = true;
            return true;
        }
        return false;
    }

    const std::string& body = _request->getBody();

    if (_bodyBytesWritten >= body.size()) {
        ::close(_pipeFdIn[1]);
        _pipeFdIn[1] = -1;
        _inputClosed = true;
        return true;
    }

    size_t remaining = body.size() - _bodyBytesWritten;
    size_t chunkSize = remaining > 65536 ? 65536 : remaining;

    ssize_t written = write(_pipeFdIn[1], body.c_str() + _bodyBytesWritten, chunkSize);
    if (written > 0)
        _bodyBytesWritten += static_cast<size_t>(written);

    if (_bodyBytesWritten >= body.size()) {
        ::close(_pipeFdIn[1]);
        _pipeFdIn[1] = -1;
        _inputClosed = true;
        return true;
    }

    return false;
}

bool CGI::isInputClosed() const {
    return _inputClosed;
}

bool CGI::isRunning() const {
    return _running;
}

bool CGI::checkTimeout() {
    if (!_running)
        return false;

    if (time(NULL) - _startTime > CGI_TIMEOUT) {
        std::cerr << "[CGI] Timeout!" << std::endl;
        kill();
        return true;
    }

    return false;
}

bool CGI::readOutput(std::string& output) {
    return readOutputNonBlocking(output);
}

int CGI::getExitStatus() const {
    return _exitStatus;
}

pid_t CGI::getPid() const {
    return _pid;
}

int CGI::getOutputFd() const {
    return _pipeFdOut[0];
}

int CGI::getInputFd() const {
    return _pipeFdIn[1];
}

void CGI::closePipes() {
    if (_pipeFdIn[0] != -1) { ::close(_pipeFdIn[0]); _pipeFdIn[0] = -1; }
    if (_pipeFdIn[1] != -1) { ::close(_pipeFdIn[1]); _pipeFdIn[1] = -1; }
    if (_pipeFdOut[0] != -1) { ::close(_pipeFdOut[0]); _pipeFdOut[0] = -1; }
    if (_pipeFdOut[1] != -1) { ::close(_pipeFdOut[1]); _pipeFdOut[1] = -1; }
}

void CGI::kill() {
    if (_pid > 0 && _running) {
        ::kill(_pid, SIGKILL);
        waitpid(_pid, NULL, 0);
        _running = false;
    }
    closePipes();
}

bool CGI::readOutputNonBlocking(std::string& output) {
    if (_pipeFdOut[0] == -1) {
        output = _output;
        return !_running;
    }

    char buffer[4096];
    bool gotEof = false;

    while (true) {
        ssize_t bytesRead = read(_pipeFdOut[0], buffer, sizeof(buffer));
        if (bytesRead > 0) {
            if (!appendOutputChunk(buffer, bytesRead)) {
                _running = false;
                output.clear();
                return true;
            }
            continue;
        }
        if (bytesRead == 0) {
            gotEof = true;
        }
        break;
    }

    if (!gotEof) {
        output.clear();
        return false;
    }

    ::close(_pipeFdOut[0]);
    _pipeFdOut[0] = -1;

    if (_outputFd != -1) {
        ::close(_outputFd);
        _outputFd = -1;
    }

    int status = 0;
    pid_t result = waitpid(_pid, &status, 0);
    _running = false;

    if (result > 0) {
        if (WIFEXITED(status))
            _exitStatus = WEXITSTATUS(status);
        else
            _exitStatus = 1;
    } else if (_exitStatus == -1) {
        _exitStatus = 0;
    }

    output = _output;
    return true;
}