
#include <iostream>
#include "HttpServer.h"

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "        Gomoku Game Server" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    
    HttpServer server(8000);
    
    std::cout << "Starting server on port 8000..." << std::endl;
    std::cout << "Press Ctrl+C to stop the server." << std::endl;
    std::cout << std::endl;
    
    if (!server.Start()) {
        std::cerr << "Failed to start server!" << std::endl;
        return 1;
    }
    
    return 0;
}
