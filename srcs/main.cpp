
#include "Webserv.hpp"

int main(int ac, char **av)
{
    try
    {
        if (ac != 2)
            throw std::runtime_error("Usage: ./webserv <config_file>");

        Webserv server(av[1]);
		std::cout << "saiu\n";
        //server.run();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}


/*#define PORT 8080

// Função auxiliar para meter fd como non-blocking
void setNonBlocking(int fd) {
    fcntl(fd, F_SETFL, O_NONBLOCK);
}

int main() {
    // 1. Criar Socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket"); return 1; }

    // Permitir reutilizar a porta logo a seguir a fechar (evita "Address already in use")
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 2. Bind
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind"); return 1;
    }

    // 3. Listen
    if (listen(server_fd, 10) < 0) { perror("listen"); return 1; }

    std::cout << "Server listening on port " << PORT << "..." << std::endl;

    // 4. Setup do POLL
    std::vector<struct pollfd> pfds;
    
    // Adicionar o server socket (listener)
    struct pollfd listener;
    listener.fd = server_fd;
    listener.events = POLLIN;
    pfds.push_back(listener);

    // 5. Loop Principal
    while (true) {
        int poll_count = poll(&pfds[0], pfds.size(), -1); // -1 = infinito
        if (poll_count < 0) { perror("poll"); break; }

        // Iterar pelos fds que têm eventos
        // Usamos size_t e índice porque podemos adicionar coisas ao vetor durante o loop
        for (size_t i = 0; i < pfds.size(); i++) {
            
            // Verifica se há dados para ler
            if (pfds[i].revents & POLLIN) {
                
                // CASO 1: É o socket do servidor -> Aceitar nova conexão
                if (pfds[i].fd == server_fd) {
                    int new_fd = accept(server_fd, NULL, NULL);
                    if (new_fd >= 0) {
                        setNonBlocking(new_fd); // Importante para o projeto
                        
                        struct pollfd client;
                        client.fd = new_fd;
                        client.events = POLLIN; // Queremos ler o que o cliente manda
                        pfds.push_back(client);
                        
                        std::cout << ">> Nova conexao: FD " << new_fd << std::endl;
                    }
                } 
                // CASO 2: É um cliente a mandar dados
                else {
                    char buffer[4096];
                    memset(buffer, 0, sizeof(buffer));
                    
                    int bytes = recv(pfds[i].fd, buffer, sizeof(buffer) - 1, 0);
                    
                    if (bytes <= 0) {
                        // Erro ou conexão fechada pelo cliente
                        close(pfds[i].fd);
                        pfds.erase(pfds.begin() + i);
                        i--; // Ajustar índice após remover
                        std::cout << ">> Conexao fechada." << std::endl;
                    } else {
                        // Mostrar o Request cru
                        std::cout << "\n--- REQUEST RECEBIDO (" << bytes << " bytes) ---" << std::endl;
                        std::cout << buffer << std::endl;
                        std::cout << "-----------------------------" << std::endl;

                        // Enviar resposta simples (fake HTTP)
                        std::string response = 
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/plain\r\n"
                            "Content-Length: 12\r\n"
                            "\r\n"
                            "Hello World!";
                            
                        send(pfds[i].fd, response.c_str(), response.size(), 0);
                    }
                }
            }
        }
    }

    close(server_fd);
    return 0;
}*/
