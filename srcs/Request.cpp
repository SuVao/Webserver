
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

const std::string& Request::getBody() const
{
	return _body;
}

bool Request::isValid() const
{
	if (_method != "GET" && _method != "POST" && _method != "DELETE")
		return false;
	if (_version != "HTTP/1.1")
		return false;
	if (_headers.find("Host") == _headers.end())
		return false;
	return true;
}

void Request::parse(const std::string& raw)
{
	size_t pos = raw.find("\r\n");
	if (pos == std::string::npos)
		return;
	
	std::string request_line = raw.substr(0, pos);
	size_t pos1 = request_line.find(' ');
	size_t pos2 = request_line.find(' ', pos1 + 1);

	_method = request_line.substr(0, pos1);
	_path = request_line.substr(pos1 + 1, pos2 - pos1 - 1);
	_version = request_line.substr(pos2 + 1);

	if (!isValid())
		return ;
	size_t headers_start = pos + 2;
	size_t headers_end = raw.find("\r\n\r\n");

	if (headers_end == std::string::npos)
		return;
	std::string headers_block = raw.substr(headers_start, headers_end - headers_start);
	std::istringstream iss(headers_block);
	std::string line;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);

		size_t sep = line.find(':');

		if (sep == std::string::npos)
			continue;

		std::string key = line.substr(0, sep);
		std::string value = line.substr(sep + 1);

		if (!value.empty() && value[0] == ' ')
			value.erase(0, 1);
		
		_headers[key] = value;
	}
	_body = raw.substr(headers_end + 4);
}

