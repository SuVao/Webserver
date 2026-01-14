
#include <string>
#include "Request.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>

class CGI 
{
	private:
		std::string _script;
		std::string _interpreter;
		int			_pipe_in[2];  // Pai escreve (body), Filho lê (STDIN)
		int			_pipe_out[2]; // Filho escreve (result), Pai lê (STDOUT)
		pid_t		_pid;

	public:
		CGI(const std::string &script, const std::string &interpreter);

		// Inicia o processo e retorna o par de FDs para o servidor gerir
		void start(const Request &req);

		int getReadFd() const;
		int getWriteFd() const; 
};