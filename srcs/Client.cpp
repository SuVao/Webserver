#include "Client.hpp"
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
#include <cctype>

static std::string toLowerCopy(std::string s)
{
	for (size_t i = 0; i < s.size(); ++i)
		s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
	return s;
}

Client::Client(int fd)
	: _fd(fd), _listener_fd(-1),
	  _recv_buffer(""), _send_buffer(""),
	  _request(NULL), _state(STATE_READING), _bytes_sent(0),
	  _last_activity(std::time(NULL)),
	  _cgi(NULL), _cgi_in(""), _cgi_in_pos(0), _cgi_out(""),
	  _cgi_stdout_eof(false), _cgi_exited(false), _cgi_start(0)
{
}

Client::Client(int fd, int listener_fd)
	: _fd(fd), _listener_fd(listener_fd),
	  _recv_buffer(""), _send_buffer(""),
	  _request(NULL), _state(STATE_READING), _bytes_sent(0),
	  _last_activity(std::time(NULL)),
	  _cgi(NULL), _cgi_in(""), _cgi_in_pos(0), _cgi_out(""),
	  _cgi_stdout_eof(false), _cgi_exited(false), _cgi_start(0)
{
}

Client::~Client()
{
	if (_request) delete _request;
	stopCGI();
}

void Client::touch() { _last_activity = std::time(NULL); }
time_t Client::lastActivity() const { return _last_activity; }

bool Client::receiveOnce()
{
	char buffer[4096];
	std::memset(buffer, 0, sizeof(buffer));

	ssize_t bytes = recv(_fd, buffer, sizeof(buffer) - 1, 0);
	if (bytes <= 0)
		return false;

	_recv_buffer.append(buffer, bytes);
	touch();
	return true;
}

bool Client::requestComplete() const
{
	size_t header_end = _recv_buffer.find("\r\n\r\n");
	if (header_end == std::string::npos)
		return false;

	std::string headers = toLowerCopy(_recv_buffer.substr(0, header_end));

	// chunked
	if (headers.find("transfer-encoding: chunked") != std::string::npos)
{
    size_t body_start = header_end + 4;

    // Aceita final chunk tanto no início do body como após algum chunk
    if (_recv_buffer.find("0\r\n\r\n", body_start) != std::string::npos)
        return true;
    if (_recv_buffer.find("\r\n0\r\n\r\n", body_start) != std::string::npos)
        return true;

    return false;
}

	// content-length
	size_t cl_pos = headers.find("content-length:");
	if (cl_pos != std::string::npos)
	{
		size_t cl_start = cl_pos + 15;
		size_t cl_end = headers.find("\r\n", cl_start);
		if (cl_end == std::string::npos) return false;

		std::string cl_str = headers.substr(cl_start, cl_end - cl_start);
		while (!cl_str.empty() && (cl_str[0] == ' ' || cl_str[0] == '\t'))
			cl_str.erase(0, 1);

		int content_length = std::atoi(cl_str.c_str());
		if (content_length < 0) content_length = 0;

		size_t body_start = header_end + 4;
		return (_recv_buffer.size() - body_start) >= static_cast<size_t>(content_length);
	}

	return true;
}

void Client::parseRequest()
{
	if (_request) delete _request;
	_request = new Request(_recv_buffer);
}

bool Client::sendOnce()
{
	if (_send_buffer.empty())
		return true;

	ssize_t bytes = send(_fd,
						_send_buffer.c_str() + _bytes_sent,
						_send_buffer.size() - _bytes_sent,
						0);
	if (bytes <= 0)
		return false;

	_bytes_sent += static_cast<size_t>(bytes);
	touch();

	if (_bytes_sent >= _send_buffer.size())
	{
		_state = STATE_DONE;
		return true;
	}
	return false;
}

void Client::setResponse(const std::string& response)
{
	_send_buffer = response;
	_bytes_sent = 0;
	_state = STATE_WRITING;
}

int Client::getFd() const { return _fd; }
int Client::getListenerFd() const { return _listener_fd; }
ClientState Client::getState() const { return _state; }
void Client::setState(ClientState state) { _state = state; }
Request* Client::getRequest() { return _request; }

/* CGI */

bool Client::startCGI(const std::string& script, const std::string& interpreter)
{
	stopCGI();
	if (!_request) return false;

	_cgi = new CGI(script, interpreter);
	if (!_cgi->start(*_request))
	{
		delete _cgi;
		_cgi = NULL;
		return false;
	}

	_cgi_in = _request->getBody();
	_cgi_in_pos = 0;
	_cgi_out.clear();
	_cgi_stdout_eof = false;
	_cgi_exited = false;
	_cgi_start = std::time(NULL);

	// IMPORTANT: se não há body, fecha já o stdin do CGI (EOF),
	// senão alguns CGIs ficam bloqueados à espera de input.
	if (_cgi_in.empty() && _cgi->getWriteFd() >= 0)
		_cgi->closeWriteFd();

	_state = STATE_CGI;
	return true;
}

bool Client::cgiHasWrite() const
{
	if (!_cgi) return false;
	if (_cgi->getWriteFd() < 0) return false;
	return _cgi_in_pos < _cgi_in.size();
}

int Client::cgiReadFd() const
{
	if (!_cgi) return -1;
	return _cgi->getReadFd();
}

int Client::cgiWriteFd() const
{
	if (!_cgi) return -1;
	return _cgi->getWriteFd();
}

bool Client::cgiWriteOnce()
{
	if (!_cgi) return false;
	int fd = _cgi->getWriteFd();
	if (fd < 0) return true;

	if (_cgi_in_pos >= _cgi_in.size())
	{
		_cgi->closeWriteFd();
		return true;
	}

	size_t remaining = _cgi_in.size() - _cgi_in_pos;
	size_t chunk = remaining > 4096 ? 4096 : remaining;

	ssize_t w = write(fd, _cgi_in.data() + _cgi_in_pos, chunk);
	if (w <= 0)
		return false;

	_cgi_in_pos += static_cast<size_t>(w);
	touch();

	if (_cgi_in_pos >= _cgi_in.size())
		_cgi->closeWriteFd();

	return true;
}

bool Client::cgiReadOnce()
{
	if (!_cgi) return false;
	int fd = _cgi->getReadFd();
	if (fd < 0) return true;

	char buf[4096];
	ssize_t r = read(fd, buf, sizeof(buf));
	if (r > 0)
	{
		_cgi_out.append(buf, r);
		touch();
		return true;
	}
	if (r == 0)
	{
		_cgi_stdout_eof = true;
		_cgi->closeReadFd();
		touch();
		return true;
	}
	return false;
}

void Client::cgiPollExitOnce()
{
	if (!_cgi || _cgi_exited) return;
	int st = 0;
	if (_cgi->pollExit(st))
		_cgi_exited = true;
}

bool Client::cgiDone() const
{
	return _cgi_stdout_eof && _cgi_exited;
}

bool Client::cgiTimedOut(time_t now, int seconds) const
{
	if (_cgi_start == 0) return false;
	return (now - _cgi_start) > seconds;
}

const std::string& Client::cgiOutput() const { return _cgi_out; }

void Client::stopCGI()
{
	if (_cgi)
	{
		delete _cgi;
		_cgi = NULL;
	}
	_cgi_in.clear();
	_cgi_out.clear();
	_cgi_in_pos = 0;
	_cgi_stdout_eof = false;
	_cgi_exited = false;
	_cgi_start = 0;
}