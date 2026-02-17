#pragma once

#include <string>
#include "Request.hpp"
#include <sys/types.h>

class CGI
{
private:
	std::string _script;
	std::string _interpreter;
	int         _pipe_in[2];   // parent writes to [1]
	int         _pipe_out[2];  // parent reads from [0]
	pid_t       _pid;

private:
	char** buildEnv(const Request& req);
	void   freeEnv(char** env);

public:
	CGI(const std::string &script, const std::string &interpreter);
	~CGI();

	bool start(const Request &req);

	int  getReadFd() const;    // CGI stdout (parent reads)
	int  getWriteFd() const;   // CGI stdin  (parent writes)

	void closeReadFd();
	void closeWriteFd();

	// non-blocking process check (NOT I/O)
	bool pollExit(int &status);

	pid_t getPid() const;
};