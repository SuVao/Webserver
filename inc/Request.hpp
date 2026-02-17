#pragma once

#include <iostream>
#include <map>
#include <sys/types.h>
#include <string>
#include <sstream>
#include <cstdlib>

class Request {
private:
	std::string							_method;
	std::string							_path;
	std::string							_query_string;
	std::string							_version;
	std::map<std::string, std::string> 	_headers;
	std::string							_body;
	std::string							_buffer;
	bool								_valid;

public:
	Request();
	Request(char *request);
	Request(const std::string &raw);
	
	void parse(const std::string &raw);
	
	const std::string& getMethod() const;
	const std::string& getPath() const;
	const std::string& getQueryString() const;
	const std::string& getVersion() const;
	const std::string& getBuffer() const;
	const std::string& getBody() const;
	const std::string& getHeader(const std::string& key) const;
	bool hasHeader(const std::string& key) const;
	int getContentLength() const;
	bool isValid() const;
};