
#include "CGI.hpp"

CGI::CGI(const std::string& script, const std::string& interpreter) : _script(script), _interpreter(interpreter)
{}

int CGI::getReadFd() const
{
	return _pipe_out[0];
}

int CGI::getWriteFd() const 
{
	return _pipe_in[1];	
}

void CGI::start(const Request& req)
{
	pipe(_pipe_in);
	pipe(_pipe_out);

	_pid = fork();
	if (_pid == 0) 
	{
		// Redireciona STDIN para o pipe de entrada (onde o servidor enviará o body)
		dup2(_pipe_in[0], STDIN_FILENO);
		// Redireciona STDOUT para o pipe de saída (onde o script enviará o resultado)
		dup2(_pipe_out[1], STDOUT_FILENO);

		close(_pipe_in[1]);
		close(_pipe_out[0]);

		// Prepara variáveis de ambiente (essencial para o script saber o tamanho do body)
		char *env[] = {
			(char*)"REQUEST_METHOD=POST",
			(char*)(std::string("CONTENT_LENGTH=") + req.getBody()).c_str(),
			NULL
		};

		char *args[] = {(char*)_interpreter.c_str(), (char*)_script.c_str(), NULL};
		execve(args[0], args, env);
		exit(1);
	}

	// Pai fecha os lados que não usa
	close(_pipe_in[0]);
	close(_pipe_out[1]);

	// Define os pipes como non-blocking para o select
	fcntl(_pipe_in[1], F_SETFL, O_NONBLOCK);
	fcntl(_pipe_out[0], F_SETFL, O_NONBLOCK);
}