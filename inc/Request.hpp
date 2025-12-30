
#pragma once

#include <iostream>
#include <map>
#include <sys/types.h>
#include <string>

struct httpRequest
{
	enum options
	{
		POST,
		GET,
		DELETE,
		UNKNOW
	};
};



class Request {
private:
	std::string							_method;
	std::string							_path;
	std::string							_version;
	std::map<std::string, std::string> 	_headers;
	std::string							_body;
	std::string							buffer;
public:
	Request(char *request);
	void parse(const std::string &raw);
	const std::string& getMethod() const;
	const std::string& getPath() const;
	const std::string& getBuffer() const;
};
