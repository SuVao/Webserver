#pragma once

#include "Request.hpp"
#include "CGI.hpp"
#include <string>
#include <ctime>

enum ClientState {
	STATE_READING,
	STATE_WRITING,
	STATE_CGI,
	STATE_DONE
};

class Client {
private:
	int          _fd;
	int          _listener_fd;

	std::string  _recv_buffer;
	std::string  _send_buffer;
	Request*     _request;
	ClientState  _state;
	size_t       _bytes_sent;
	time_t       _last_activity;

	// CGI
	CGI*         _cgi;
	std::string  _cgi_in;
	size_t       _cgi_in_pos;
	std::string  _cgi_out;
	bool         _cgi_stdout_eof;
	bool         _cgi_exited;
	time_t       _cgi_start;

public:
	Client(int fd);
	Client(int fd, int listener_fd);
	~Client();

	bool receiveOnce();     // only if FD_ISSET(fd, readfds)
	bool sendOnce();        // only if FD_ISSET(fd, writefds)

	bool requestComplete() const;
	void parseRequest();
	void setResponse(const std::string& response);

	int getFd() const;
	int getListenerFd() const;

	ClientState getState() const;
	void setState(ClientState state);

	Request* getRequest();

	time_t lastActivity() const;
	void touch();

	// CGI
	bool startCGI(const std::string& script, const std::string& interpreter);
	bool cgiHasWrite() const;
	int  cgiReadFd() const;
	int  cgiWriteFd() const;

	bool cgiWriteOnce();   // only if FD_ISSET(cgiWriteFd, writefds)
	bool cgiReadOnce();    // only if FD_ISSET(cgiReadFd, readfds)
	void cgiPollExitOnce();

	bool cgiDone() const;
	bool cgiTimedOut(time_t now, int seconds) const;
	const std::string& cgiOutput() const;

	void stopCGI();
};