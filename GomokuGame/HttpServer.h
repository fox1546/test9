#pragma once
#include <WinSock2.h>
#include <string>
#include <map>
#include <thread>
#include <mutex>
#include <vector>

class HttpServer {
public:
    HttpServer(int port = 8000);
    ~HttpServer();
    bool Start();
    void Stop();
    void HandleClient(SOCKET clientSocket);
    
private:
    int m_port;
    SOCKET m_serverSocket;
    bool m_running;
    std::mutex m_mutex;
    
    std::string ReadHttpRequest(SOCKET clientSocket);
    std::string ParseRequest(const std::string& request, std::string& method, std::string& path, std::map<std::string, std::string>& headers, std::string& body);
    std::string ProcessRequest(const std::string& method, const std::string& path, const std::map<std::string, std::string>& headers, const std::string& body);
    
    std::string CreateResponse(const std::string& content, const std::string& contentType = "text/html", int statusCode = 200);
    std::string CreateJsonResponse(const std::string& jsonContent, int statusCode = 200);
    
    std::string GetContentType(const std::string& path);
    std::string GetFileContent(const std::string& path);
    
    std::string HandleApiRequest(const std::string& method, const std::string& path, const std::string& body);
};
