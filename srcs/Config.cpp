#include "Config.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

/**
 * @brief Converte uma string para inteiro.
 * @param s String contendo o número.
 * @return O valor inteiro convertido.
 */
int toInt(const std::string& s) 
{
    std::istringstream iss(s);
    int res;
    iss >> res;
    return res;
}

/**
 * @brief Remove espaços em branco e caracteres de formatação/sintaxe 
 * das extremidades de uma string.
 * @param str A string original.
 * @return Uma nova string limpa.
 */
static std::string trim(const std::string &str) 
{
    size_t start = str.find_first_not_of(" \t\r\n");
    size_t end = str.find_last_not_of(" \t\r\n;{}");
    
    if (start == std::string::npos) 
        return "";
    return str.substr(start, end - start + 1);
}

/**
 * @brief Divide uma string de métodos HTTP (ex: "GET POST") num vetor.
 * @param s String com os métodos separados por espaços.
 */
std::vector<std::string> splitMethods(const std::string& s)
{
    std::vector<std::string> methods;
    std::istringstream iss(s);
    std::string m;
    while (iss >> m) 
        methods.push_back(m);
    return methods;
}

/**
 * @brief Construtor da classe Config. 
 * Realiza o parsing do arquivo de configuração linha a linha.
 */
Config::Config(char *av)
{
    std::ifstream file(av);

    if (!file.is_open())
        throw std::runtime_error("Erro: Não foi possível abrir o arquivo de configuração.");

    std::string line;
    ServerConfig* currentServer = NULL; // Ponteiro para o servidor sendo editado
    Location* currentLoc = NULL;        // Ponteiro para a localização sendo editada
    bool inLocation = false;            // Flag de contexto
    
    while (std::getline(file, line)) 
    {
        std::string trimmed = trim(line);
        
        // Ignora linhas vazias ou comentários
        if (trimmed.empty() || trimmed[0] == '#') 
            continue;

        // Início de um bloco de servidor
        if (trimmed == "server") 
        {
            _servers.push_back(ServerConfig());
            currentServer = &_servers.back();
            currentServer->port = 80; // Default port
            continue;
        }   

        if (!currentServer)
            continue;

        // Início de um bloco de location
        if (line.find("location") != std::string::npos)
        {
            Location loc;
            std::istringstream iss(trimmed);
            std::string cmd, path;
            
            iss >> cmd >> path; // Captura "location" e "/caminho"
            loc.path = path;

            currentServer->locations.push_back(loc);
            currentLoc = &currentServer->locations.back();
            inLocation = true;
            continue;
        }   

        // Fim de um bloco (server ou location)
        if (trimmed == "}") 
        {
            inLocation = false;
            currentLoc = NULL;
            continue;
        }   

        // Extração de Key-Value (ex: root /var/www)
        std::istringstream iss(trimmed);
        std::string key, value;
        iss >> key;
        std::getline(iss, value);
        value = trim(value);    

        // Lógica de atribuição baseada no contexto (Server vs Location)
        if (inLocation && currentLoc) 
        {
            if (key == "root")
				currentLoc->root = value;
            else if (key == "index")    
				currentLoc->index = value;
            else if (key == "methods")  
				currentLoc->methods = splitMethods(value);
            else if (key == "cgi_pass") 
				currentLoc->cgi_pass = value;
        }
        else 
        {
            if (key == "listen")        
				currentServer->port = toInt(value);
            else if (key == "host")     
				currentServer->host = value;
            else if (key == "root")     
				currentServer->root = value;
            else if (key == "index")    
				currentServer->index = value;
        }
    }
}

/**
 * @brief Encontra a localização que melhor corresponde ao URI da requisição.
 * Utiliza o algoritmo de "Longest Prefix Match".
 * * @param server Referência para o servidor atual.
 * @param requestPath O caminho vindo da URL (ex: /images/logo.png).
 * @return Ponteiro para a Location correspondente ou NULL.
 */
Location* findLocation(ServerConfig& server, std::string requestPath)
{
    Location* bestMatch = NULL;

    for (size_t i = 0; i < server.locations.size(); ++i)
    {
        // Verifica se o path da requisição começa com o path configurado na location
        if (requestPath.find(server.locations[i].path) == 0) 
        {
            // Se já temos um match, comparamos o tamanho.
            // O match mais longo e específico ganha.
            if (!bestMatch || server.locations[i].path.length() > bestMatch->path.length()) 
            {
                bestMatch = &server.locations[i];
            }
        }
    }
    return bestMatch;
}

/**
 * @brief Getter seguro para um servidor específico.
 * @param index Índice no vetor de servidores.
 */
const ServerConfig& Config::getServers(int index) const 
{
    if (index < 0 || static_cast<size_t>(index) >= _servers.size())
        throw std::runtime_error("Index de servidor inválido");
    return _servers[index];
}