#include "HttpServer.h"
#include "GameRoom.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <regex>
#include <Windows.h>

#pragma comment(lib, "ws2_32.lib")

std::vector<std::string> GetBasePaths() {
    std::vector<std::string> paths;
    
    char buffer[MAX_PATH];
    GetModuleFileNameA(NULL, buffer, MAX_PATH);
    std::string exePath(buffer);
    size_t lastSlash = exePath.find_last_of("\\/");
    if (lastSlash != std::string::npos) {
        std::string exeDir = exePath.substr(0, lastSlash);
        paths.push_back(exeDir + "\\www");
        paths.push_back(exeDir + "\\..\\www");
        paths.push_back(exeDir + "\\..\\..\\www");
    }
    
    paths.push_back("www");
    paths.push_back("..\\www");
    paths.push_back("..\\..\\www");
    
    return paths;
}

bool FileExists(const std::string& path) {
    std::ifstream file(path);
    return file.good();
}

std::string FindWwwPath() {
    std::vector<std::string> paths = GetBasePaths();
    for (const auto& path : paths) {
        std::string testPath = path + "\\index.html";
        if (FileExists(testPath)) {
            std::cout << "Found www directory at: " << path << std::endl;
            return path;
        }
    }
    return "www";
}

static std::string g_wwwPath = "";

HttpServer::HttpServer(int port) : m_port(port), m_serverSocket(INVALID_SOCKET), m_running(false) {
}

HttpServer::~HttpServer() {
    Stop();
}

bool HttpServer::Start() {
    g_wwwPath = FindWwwPath();
    std::cout << "WWW path: " << g_wwwPath << std::endl;
    
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cerr << "WSAStartup failed: " << result << std::endl;
        return false;
    }
    
    m_serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_serverSocket == INVALID_SOCKET) {
        std::cerr << "Socket creation failed: " << WSAGetLastError() << std::endl;
        WSACleanup();
        return false;
    }
    
    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(m_port);
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    
    result = bind(m_serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    if (result == SOCKET_ERROR) {
        std::cerr << "Bind failed: " << WSAGetLastError() << std::endl;
        closesocket(m_serverSocket);
        WSACleanup();
        return false;
    }
    
    result = listen(m_serverSocket, SOMAXCONN);
    if (result == SOCKET_ERROR) {
        std::cerr << "Listen failed: " << WSAGetLastError() << std::endl;
        closesocket(m_serverSocket);
        WSACleanup();
        return false;
    }
    
    m_running = true;
    std::cout << "Server started on port " << m_port << std::endl;
    std::cout << "Open browser and go to: http://localhost:" << m_port << std::endl;
    
    while (m_running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(m_serverSocket, &readfds);
        
        timeval timeout = {1, 0};
        int selectResult = select(0, &readfds, nullptr, nullptr, &timeout);
        
        if (selectResult > 0 && FD_ISSET(m_serverSocket, &readfds)) {
            SOCKET clientSocket = accept(m_serverSocket, nullptr, nullptr);
            if (clientSocket != INVALID_SOCKET) {
                std::thread clientThread(&HttpServer::HandleClient, this, clientSocket);
                clientThread.detach();
            }
        }
    }
    
    return true;
}

void HttpServer::Stop() {
    m_running = false;
    if (m_serverSocket != INVALID_SOCKET) {
        closesocket(m_serverSocket);
        m_serverSocket = INVALID_SOCKET;
    }
    WSACleanup();
}

void HttpServer::HandleClient(SOCKET clientSocket) {
    std::string request = ReadHttpRequest(clientSocket);
    
    if (!request.empty()) {
        std::string method, path, body;
        std::map<std::string, std::string> headers;
        std::string error = ParseRequest(request, method, path, headers, body);
        
        std::string response;
        if (error.empty()) {
            response = ProcessRequest(method, path, headers, body);
        } else {
            response = CreateResponse("Bad Request: " + error, "text/plain", 400);
        }
        
        send(clientSocket, response.c_str(), (int)response.length(), 0);
    }
    
    closesocket(clientSocket);
}

std::string HttpServer::ReadHttpRequest(SOCKET clientSocket) {
    std::string request;
    char buffer[4096];
    int bytesRead;
    
    while (true) {
        bytesRead = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (bytesRead <= 0) {
            break;
        }
        buffer[bytesRead] = '\0';
        request += buffer;
        
        if (request.find("\r\n\r\n") != std::string::npos) {
            size_t contentLengthPos = request.find("Content-Length:");
            if (contentLengthPos != std::string::npos) {
                size_t endOfLine = request.find("\r\n", contentLengthPos);
                std::string contentLengthStr = request.substr(contentLengthPos + 15, endOfLine - contentLengthPos - 15);
                int contentLength = std::stoi(contentLengthStr);
                
                size_t headerEnd = request.find("\r\n\r\n") + 4;
                while (request.length() - headerEnd < contentLength) {
                    bytesRead = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
                    if (bytesRead <= 0) {
                        break;
                    }
                    buffer[bytesRead] = '\0';
                    request += buffer;
                }
            }
            break;
        }
    }
    
    return request;
}

std::string HttpServer::ParseRequest(const std::string& request, std::string& method, std::string& path, std::map<std::string, std::string>& headers, std::string& body) {
    size_t firstLineEnd = request.find("\r\n");
    if (firstLineEnd == std::string::npos) {
        return "Invalid request line";
    }
    
    std::string firstLine = request.substr(0, firstLineEnd);
    size_t methodEnd = firstLine.find(' ');
    if (methodEnd == std::string::npos) {
        return "Invalid method";
    }
    method = firstLine.substr(0, methodEnd);
    
    size_t pathEnd = firstLine.find(' ', methodEnd + 1);
    if (pathEnd == std::string::npos) {
        return "Invalid path";
    }
    path = firstLine.substr(methodEnd + 1, pathEnd - methodEnd - 1);
    
    size_t headerStart = firstLineEnd + 2;
    size_t headerEnd = request.find("\r\n\r\n");
    if (headerEnd == std::string::npos) {
        return "Invalid headers";
    }
    
    std::string headersStr = request.substr(headerStart, headerEnd - headerStart);
    size_t pos = 0;
    while (pos < headersStr.length()) {
        size_t lineEnd = headersStr.find("\r\n", pos);
        if (lineEnd == std::string::npos) {
            break;
        }
        std::string line = headersStr.substr(pos, lineEnd - pos);
        size_t colonPos = line.find(':');
        if (colonPos != std::string::npos) {
            std::string key = line.substr(0, colonPos);
            std::string value = line.substr(colonPos + 2);
            headers[key] = value;
        }
        pos = lineEnd + 2;
    }
    
    if (headerEnd + 4 < request.length()) {
        body = request.substr(headerEnd + 4);
    }
    
    return "";
}

std::string HttpServer::ProcessRequest(const std::string& method, const std::string& path, const std::map<std::string, std::string>& headers, const std::string& body) {
    std::cout << "Request: " << method << " " << path << std::endl;
    
    if (path.substr(0, 4) == "/api") {
        return HandleApiRequest(method, path, body);
    }
    
    std::string filePath = path;
    if (filePath == "/" || filePath.empty()) {
        filePath = "/index.html";
    }
    
    std::string content = GetFileContent(filePath);
    if (content.empty()) {
        return CreateResponse("404 Not Found", "text/plain", 404);
    }
    
    std::string contentType = GetContentType(filePath);
    return CreateResponse(content, contentType);
}

std::string HttpServer::CreateResponse(const std::string& content, const std::string& contentType, int statusCode) {
    std::ostringstream response;
    
    std::string statusText;
    switch (statusCode) {
        case 200: statusText = "OK"; break;
        case 400: statusText = "Bad Request"; break;
        case 404: statusText = "Not Found"; break;
        case 500: statusText = "Internal Server Error"; break;
        default: statusText = "OK"; break;
    }
    
    response << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n";
    response << "Content-Type: " << contentType << "; charset=utf-8\r\n";
    response << "Content-Length: " << content.length() << "\r\n";
    response << "Connection: close\r\n";
    response << "Access-Control-Allow-Origin: *\r\n";
    response << "\r\n";
    response << content;
    
    return response.str();
}

std::string HttpServer::CreateJsonResponse(const std::string& jsonContent, int statusCode) {
    return CreateResponse(jsonContent, "application/json", statusCode);
}

bool EndsWith(const std::string& str, const std::string& suffix) {
    if (str.length() < suffix.length()) return false;
    return str.compare(str.length() - suffix.length(), suffix.length(), suffix) == 0;
}

std::string HttpServer::GetContentType(const std::string& path) {
    if (EndsWith(path, ".html")) return "text/html";
    if (EndsWith(path, ".css")) return "text/css";
    if (EndsWith(path, ".js")) return "application/javascript";
    if (EndsWith(path, ".json")) return "application/json";
    if (EndsWith(path, ".png")) return "image/png";
    if (EndsWith(path, ".jpg") || EndsWith(path, ".jpeg")) return "image/jpeg";
    if (EndsWith(path, ".gif")) return "image/gif";
    return "text/plain";
}

std::string NormalizePath(const std::string& path) {
    std::string result = path;
    for (size_t i = 0; i < result.length(); i++) {
        if (result[i] == '/') {
            result[i] = '\\';
        }
    }
    return result;
}

std::string HttpServer::GetFileContent(const std::string& path) {
    std::string basePath = g_wwwPath.empty() ? "www" : g_wwwPath;
    std::string filePath = basePath + NormalizePath(path);
    
    std::cout << "Trying to open: " << filePath << std::endl;
    
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open: " << filePath << std::endl;
        return "";
    }
    
    std::ostringstream content;
    content << file.rdbuf();
    return content.str();
}

std::string HttpServer::HandleApiRequest(const std::string& method, const std::string& path, const std::string& body) {
    GameRoomManager& manager = GameRoomManager::GetInstance();
    
    if (path == "/api/join" && method == "POST") {
        return CreateJsonResponse(manager.JoinRoom(body));
    }
    
    if (path == "/api/status" && method == "POST") {
        return CreateJsonResponse(manager.GetGameStatus(body));
    }
    
    if (path == "/api/move" && method == "POST") {
        return CreateJsonResponse(manager.MakeMove(body));
    }
    
    if (path == "/api/leave" && method == "POST") {
        return CreateJsonResponse(manager.LeaveRoom(body));
    }
    
    return CreateJsonResponse("{\"error\": \"Invalid API endpoint\"}", 404);
}
