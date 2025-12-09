🧩 O que é o Webserv

O Webserv é um servidor HTTP que:

	Recebe requisições (requests) de um navegador ou ferramenta como curl ou Postman.

	Processa essas requisições (interpreta headers, paths, métodos — GET, POST, DELETE...).

	Envia de volta uma resposta HTTP (response), que pode ser uma página HTML, um erro 404, o resultado de um CGI, etc.

	Em outras palavras: é o "motor" que serve páginas da web, implementado totalmente por ti.

🧱 Estrutura geral (em alto nível)

Aqui está uma visão conceitual, sem código, de como o projeto normalmente se organiza:

Webserv/
├── config/
│   ├── config_parser.cpp/.hpp   → Lê e interpreta o ficheiro .conf
│   └── server_config.cpp/.hpp   → Estrutura de configuração (portas, roots, etc.)
│x
├── core/
│   ├── main.cpp                 → Inicia o servidor, faz parsing da config
│   ├── server.cpp/.hpp          → Classe principal do servidor
│   ├── socket.cpp/.hpp          → Criação e gestão de sockets
│   ├── epoll/poll/select.cpp    → Multiplexação (esperar múltiplos clientes)
│   └── connection.cpp/.hpp      → Gestão das ligações ativas (clientes)
│
├── http/
│   ├── request.cpp/.hpp         → Parser de requests HTTP
│   ├── response.cpp/.hpp        → Geração de respostas HTTP
│   ├── cgi_handler.cpp/.hpp     → Execução de scripts CGI
│   └── error_handler.cpp/.hpp   → Tratamento de erros HTTP
│
├── utils/
│   ├── logger.cpp/.hpp          → Logs e debug
│   ├── file_utils.cpp/.hpp      → Leitura de ficheiros, paths
│   └── string_utils.cpp/.hpp    → Funções auxiliares
│
└── Makefile


Essa estrutura pode variar, mas normalmente segue essa ideia modular.

⚙️ Fluxo de funcionamento

Configuração
	O servidor lê o ficheiro .conf (semelhante ao do Nginx) e cria uma lista de “servidores virtuais” com suas portas, roots, métodos permitidos, etc.

Criação de sockets
	O programa cria um socket para cada listen configurado (por exemplo, 127.0.0.1:8080).

Loop principal (event loop)
	O servidor entra num loop infinito onde:

		Espera novos clientes (via poll, epoll ou select).

		Lê dados das conexões existentes.

		Processa as requisições recebidas.

		Envia respostas de volta.

Parsing da request
	O servidor analisa a requisição HTTP (método, headers, corpo, etc.).

Processamento
	Decide o que fazer com base na configuração:

	Se for um ficheiro estático → lê e devolve.

	Se for um CGI (ex: .php, .py) → executa e devolve a saída.

	Se o método for inválido → devolve 405 Method Not Allowed.

	Se o ficheiro não existir → devolve 404 Not Found.

Envio da resposta
	Monta a resposta HTTP (status line, headers e corpo) e envia para o cliente.

Loop continua
	Mantém as conexões vivas se permitido (keep-alive) ou fecha-as.

📘 O que estudar (por ordem lógica)
1. Fundamentos de rede

	Como funcionam sockets (bind, listen, accept, connect, send, recv).

	Diferença entre TCP e UDP.

	O que é uma porta e um IP.

	Conceitos de blocking vs non-blocking sockets.

📚 Sugestão:

	“Beej’s Guide to Network Programming” (grátis online).

	Fazer pequenos programas de chat cliente-servidor.

2. HTTP Protocol

	Estrutura de uma HTTP request e response.

	Métodos: GET, POST, DELETE.

	Status codes (200, 404, 500...).

	Headers (Content-Type, Content-Length, Host, etc.).

	Como o navegador comunica com o servidor.

📚 Sugestão:
	Usa curl -v http://localhost:8080 e observa as trocas.

3. Multiplexação de I/O

	Entender select, poll e epoll.

	Permitem lidar com vários clientes simultaneamente.

	Saber como evitar busy waiting (CPU em loop infinito).

📚 Sugestão:
	Implementa um pequeno servidor de echo com poll().

4. Parsing de ficheiros e strings em C++

	Ler e interpretar ficheiros de configuração.

	Dividir strings, manipular paths, trim, etc.

5. Programação modular e OOP em C++

	Dividir o projeto em classes coesas.

	Trabalhar com std::map, std::vector, std::string, etc.

	Gestão de memória e RAII.

6. CGI (Common Gateway Interface)

	Como um servidor executa um script externo e envia a saída.

	Envio de environment variables (CONTENT_LENGTH, REQUEST_METHOD...).

	Uso de fork, execve, pipe e dup2.

7. Erros e Logs

	Como devolver erros HTTP personalizados.

	Criar logs de debug (importante para debugging).

🪜 Caminho sugerido de estudo prático

	Começa pequeno: faz um servidor TCP que devolve sempre a mesma resposta HTTP.

	Adiciona parsing: interpreta o método e o caminho da request.

	Serve ficheiros estáticos: devolve o conteúdo de um .html.

	Suporta múltiplos clientes: implementa poll().

	Adiciona CGI.

	Faz o parser do ficheiro .conf.

	Refina e modulariza o código.