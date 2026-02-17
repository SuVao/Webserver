#include "Request.hpp"
#include <cctype>
#include <cstdlib>
#include <sstream>

static std::string toLower(std::string s)
{
	for (size_t i = 0; i < s.size(); ++i)
		s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
	return s;
}

static bool unchunkBody(const std::string& in, std::string& out)
{
	out.clear();
	size_t pos = 0;

	while (true)
	{
		size_t line_end = in.find("\r\n", pos);
		if (line_end == std::string::npos) return false;

		std::string hex = in.substr(pos, line_end - pos);
		std::istringstream iss(hex);
		size_t chunk_size = 0;
		iss >> std::hex >> chunk_size;

		pos = line_end + 2;

		if (chunk_size == 0)
		{
			// final CRLF
			if (in.find("\r\n", pos) == std::string::npos) return false;
			return true;
		}

		if (pos + chunk_size > in.size()) return false;
		out.append(in.substr(pos, chunk_size));
		pos += chunk_size;

		if (in.substr(pos, 2) != "\r\n") return false;
		pos += 2;
	}
}

Request::Request() : _method(""), _path(""), _query_string(""),
					 _version(""), _body(""), _buffer(""), _valid(false)
{
}

Request::Request(char *request) : _buffer(request), _valid(false) { parse(_buffer); }
Request::Request(const std::string &raw) : _buffer(raw), _valid(false) { parse(_buffer); }

const std::string& Request::getBuffer() const { return _buffer; }
const std::string& Request::getMethod() const { return _method; }
const std::string& Request::getPath() const { return _path; }
const std::string& Request::getQueryString() const { return _query_string; }
const std::string& Request::getVersion() const { return _version; }
const std::string& Request::getBody() const { return _body; }

const std::string& Request::getHeader(const std::string& key) const
{
	static std::string empty = "";
	std::string k = toLower(key);
	std::map<std::string, std::string>::const_iterator it = _headers.find(k);
	if (it != _headers.end())
		return it->second;
	return empty;
}

bool Request::hasHeader(const std::string& key) const
{
	return _headers.find(toLower(key)) != _headers.end();
}

int Request::getContentLength() const
{
	if (hasHeader("Content-Length"))
		return std::atoi(getHeader("Content-Length").c_str());
	return 0;
}

bool Request::isValid() const { return _valid; }

void Request::parse(const std::string& raw)
{
	_valid = false;
	_headers.clear();
	_method.clear();
	_path.clear();
	_query_string.clear();
	_version.clear();
	_body.clear();

	size_t pos = raw.find("\r\n");
	if (pos == std::string::npos) return;

	std::string request_line = raw.substr(0, pos);
	size_t pos1 = request_line.find(' ');
	size_t pos2 = request_line.find(' ', pos1 + 1);
	if (pos1 == std::string::npos || pos2 == std::string::npos) return;

	_method = request_line.substr(0, pos1);
	_path = request_line.substr(pos1 + 1, pos2 - pos1 - 1);
	_version = request_line.substr(pos2 + 1);

		// Accept absolute-form request-target:
	// "http://host:port/path?x=1" -> "/path?x=1"
	if (_path.find("http://") == 0 || _path.find("https://") == 0)
	{
		size_t scheme = _path.find("://");
		size_t start = (scheme == std::string::npos) ? 0 : scheme + 3; // after "://"
		size_t slash = _path.find('/', start);
		if (slash != std::string::npos)
			_path = _path.substr(slash); // keep "/path?..."
		else
			_path = "/"; // no path in URI
	}
	size_t q = _path.find('?');
	if (q != std::string::npos)
	{
		_query_string = _path.substr(q + 1);
		_path = _path.substr(0, q);
	}

	if (_version != "HTTP/1.1" && _version != "HTTP/1.0") return;

	size_t headers_start = pos + 2;
	size_t headers_end = raw.find("\r\n\r\n");
	if (headers_end == std::string::npos) return;

	std::string headers_block = raw.substr(headers_start, headers_end - headers_start);
	std::istringstream iss(headers_block);
	std::string line;

	while (std::getline(iss, line))
	{
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);

		size_t sep = line.find(':');
		if (sep == std::string::npos) continue;

		std::string key = toLower(line.substr(0, sep));
		std::string value = line.substr(sep + 1);
		if (!value.empty() && value[0] == ' ')
			value.erase(0, 1);

		_headers[key] = value;
	}

	std::string body_raw = raw.substr(headers_end + 4);

	if (hasHeader("Transfer-Encoding"))
	{
		std::string te = toLower(getHeader("Transfer-Encoding"));
		if (te.find("chunked") != std::string::npos)
		{
			std::string un;
			if (!unchunkBody(body_raw, un)) return;
			_body = un;
			_valid = true;
			return;
		}
	}

	_body = body_raw;
	_valid = true;
}