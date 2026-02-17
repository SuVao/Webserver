#include "CGI.hpp"
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <cstring>
#include <sstream>
#include <vector>
#include <stdlib.h>

CGI::CGI(const std::string &script, const std::string &interpreter)
	: _script(script), _interpreter(interpreter), _pid(-1)
{
	_pipe_in[0] = _pipe_in[1] = -1;
	_pipe_out[0] = _pipe_out[1] = -1;
}

CGI::~CGI()
{
	if (_pipe_in[0] != -1) close(_pipe_in[0]);
	if (_pipe_in[1] != -1) close(_pipe_in[1]);
	if (_pipe_out[0] != -1) close(_pipe_out[0]);
	if (_pipe_out[1] != -1) close(_pipe_out[1]);

	if (_pid > 0)
	{
		kill(_pid, SIGKILL);
		waitpid(_pid, NULL, 0);
		_pid = -1;
	}
}

char** CGI::buildEnv(const Request& req)
{
	std::vector<std::string> env_vec;

	std::string uri = req.getPath(); // ex: "/directory/youpi.bla" ou "/cgi-bin/test.py"

	// basename de um path
	std::string script_file = _script;
	size_t ls = script_file.rfind('/');
	if (ls != std::string::npos)
		script_file = script_file.substr(ls + 1);

	std::string interp_file = _interpreter;
	size_t li = interp_file.rfind('/');
	if (li != std::string::npos)
		interp_file = interp_file.substr(li + 1);

	// Defaults (CGI normal)
	std::string script_name = uri;
	std::string path_info = "";

	// Caso especial: handler ELF do ubuntu_tester (cgi_test)
	// Aqui o "script" executado é o handler, e o recurso pedido vai em PATH_INFO.
	bool is_cgi_test = (interp_file == "cgi_test" || interp_file == "ubuntu_cgi_tester");

	env_vec.push_back("GATEWAY_INTERFACE=CGI/1.1");
	env_vec.push_back("SERVER_SOFTWARE=webserv/1.0");
	env_vec.push_back("SERVER_PROTOCOL=" + req.getVersion());
	env_vec.push_back("REQUEST_METHOD=" + req.getMethod());

	env_vec.push_back("REQUEST_URI=" + uri);
	env_vec.push_back("QUERY_STRING=" + req.getQueryString());

	if (is_cgi_test)
	{
		// O tester espera PATH_INFO não-vazio
		script_name = "/cgi-bin/cgi_test";
		path_info = uri; // ex: "/directory/youpi.bla"

		env_vec.push_back("SCRIPT_NAME=" + script_name);
		env_vec.push_back("PATH_INFO=" + path_info);

		// SCRIPT_FILENAME deve ser o executável CGI (handler)
		env_vec.push_back("SCRIPT_FILENAME=" + _interpreter);

		// E o ficheiro .bla (filesystem) vai em PATH_TRANSLATED
		env_vec.push_back("PATH_TRANSLATED=" + _script);
	}
	else
	{
		// CGI normal (/cgi-bin/script/extra)
		// script_name = "/cgi-bin/<script_file>", path_info = resto
		if (uri.find("/cgi-bin/") == 0)
		{
			std::string needle = "/" + script_file;
			size_t p = uri.find(needle);
			if (p != std::string::npos)
			{
				size_t script_end = p + needle.size();
				script_name = uri.substr(0, script_end);
				path_info = uri.substr(script_end); // "" ou "/extra"
			}
		}

		env_vec.push_back("SCRIPT_NAME=" + script_name);
		env_vec.push_back("PATH_INFO=" + path_info);
		env_vec.push_back("SCRIPT_FILENAME=" + _script);
		env_vec.push_back("PATH_TRANSLATED=" + _script);
	}

	// Host
	std::string host = req.getHeader("Host"); // "127.0.0.1:8080"
	if (!host.empty())
		env_vec.push_back("HTTP_HOST=" + host);

	// Body
	std::ostringstream oss;
	oss << req.getBody().size();
	env_vec.push_back("CONTENT_LENGTH=" + oss.str());

	std::string ct = req.getHeader("Content-Type");
	if (!ct.empty())
		env_vec.push_back("CONTENT_TYPE=" + ct);

	// compat
	env_vec.push_back("REDIRECT_STATUS=200");

	// Convert to char**
	char** env = new char*[env_vec.size() + 1];
	for (size_t i = 0; i < env_vec.size(); ++i)
	{
		env[i] = new char[env_vec[i].size() + 1];
		std::strcpy(env[i], env_vec[i].c_str());
	}
	env[env_vec.size()] = NULL;
	return env;
}

void CGI::freeEnv(char** env)
{
	if (!env) return;
	for (int i = 0; env[i]; ++i)
		delete[] env[i];
	delete[] env;
}

bool CGI::start(const Request &req)
{
	// split dir + file
	std::string script_dir = ".";
	std::string script_file = _script;
	size_t slash = _script.rfind('/');
	if (slash != std::string::npos)
	{
		script_dir = _script.substr(0, slash);
		script_file = _script.substr(slash + 1);
	}

	if (pipe(_pipe_in) < 0) return false;
	if (pipe(_pipe_out) < 0) return false;

	_pid = fork();
	if (_pid < 0) return false;

	if (_pid == 0)
	{
		dup2(_pipe_in[0], STDIN_FILENO);
		dup2(_pipe_out[1], STDOUT_FILENO);
		dup2(_pipe_out[1], STDERR_FILENO);

		close(_pipe_in[0]); close(_pipe_in[1]);
		close(_pipe_out[0]); close(_pipe_out[1]);

		chdir(script_dir.c_str());

		char** env = buildEnv(req);

		/* char* args[3];
		args[0] = const_cast<char*>(_interpreter.c_str());
		args[1] = const_cast<char*>(script_file.c_str());
		args[2] = NULL;

		execve(args[0], args, env); */
		if (_interpreter.empty())
		{
			// EXEC DIRETO (ELF CGI)
			// como fizemos chdir(script_dir), usamos path relativo "./<file>"
			std::string exec_path = "./" + script_file;

			char* args[2];
			args[0] = const_cast<char*>(exec_path.c_str());
			args[1] = NULL;

			execve(args[0], args, env);
		}
		else
		{
			// interpreter + script (python/php)
			char* args[3];
			args[0] = const_cast<char*>(_interpreter.c_str());
			args[1] = const_cast<char*>(script_file.c_str());
			args[2] = NULL;

			execve(args[0], args, env);
		}

		freeEnv(env);
		_exit(1);
	}

	// parent closes unused ends
	close(_pipe_in[0]);  _pipe_in[0] = -1;
	close(_pipe_out[1]); _pipe_out[1] = -1;

	// set non-blocking (select is the driver)
	int f1 = fcntl(_pipe_in[1], F_GETFL, 0);
	if (f1 != -1) fcntl(_pipe_in[1], F_SETFL, f1 | O_NONBLOCK);

	int f2 = fcntl(_pipe_out[0], F_GETFL, 0);
	if (f2 != -1) fcntl(_pipe_out[0], F_SETFL, f2 | O_NONBLOCK);

	return true;
}

int CGI::getReadFd() const  { return _pipe_out[0]; }
int CGI::getWriteFd() const { return _pipe_in[1]; }

void CGI::closeReadFd()
{
	if (_pipe_out[0] != -1)
	{
		close(_pipe_out[0]);
		_pipe_out[0] = -1;
	}
}

void CGI::closeWriteFd()
{
	if (_pipe_in[1] != -1)
	{
		close(_pipe_in[1]);
		_pipe_in[1] = -1;
	}
}

bool CGI::pollExit(int &status)
{
	if (_pid <= 0) return false;
	int st = 0;
	pid_t r = waitpid(_pid, &st, WNOHANG);
	if (r <= 0) return false;
	status = st;
	_pid = -1;
	return true;
}

pid_t CGI::getPid() const { return _pid; }