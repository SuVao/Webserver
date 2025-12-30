
#include "Request.hpp"

Request::Request(char *request) : buffer(request)
{
	parse(buffer);
}

const std::string& Request::getBuffer() const
{
	return buffer;
}

const std::string& Request::getMethod() const
{
	return _method;
}

const std::string& Request::getPath() const
{
	return _path;
}

void Request::parse(const std::string& raw)
{
	size_t pos = raw.find("\r\n");
	if (pos == std::string::npos)
	{
		_method = "";
		return;
	}
	std::string request_line = raw.substr(0, pos);
	size_t space = request_line.find(' ');
	if (space == std::string::npos)
	{
		_method = "";
		return;
	}
	_method = request_line.substr(0, space);
	if (_method != "GET" && _method != "POST" && _method != "DELETE")
	{
		_method = "";
		// responde se com 405
	}
	std::cout << _method << '\n';
}