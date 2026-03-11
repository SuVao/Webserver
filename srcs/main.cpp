#include "webserv.hpp"
#include "Server.hpp"

volatile sig_atomic_t g_running = 1;

void signalHandler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        std::cout << "\nReceived signal " << sig << ", shutting down..." << std::endl;
        g_running = 0;
    }
}

int main(int argc, char** argv) {
    std::string configFile = DEFAULT_CONFIG;

    if (argc > 2) {
        std::cerr << "Usage: " << argv[0] << " [configuration file]" << std::endl;
        return 1;
    }

    if (argc == 2) {
        configFile = argv[1];
    }

    // Check if config file exists
    std::ifstream testFile(configFile.c_str());
    if (!testFile.is_open()) {
        std::cerr << "Error: Cannot open configuration file: " << configFile << std::endl;
        std::cerr << "Make sure the file exists or provide a valid path." << std::endl;
        return 1;
    }
    testFile.close();

    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    signal(SIGPIPE, SIG_IGN);

    try {
        Server server;
        server.init(configFile);
        server.run();
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "Server stopped." << std::endl;
    return 0;
}