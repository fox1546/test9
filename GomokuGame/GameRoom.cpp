#include "GameRoom.h"
#include <sstream>
#include <random>
#include <chrono>

PlayerColor PieceToPlayerColor(Piece piece);

GameRoom::GameRoom(int roomId) 
    : m_roomId(roomId), m_playerCount(0), m_gameState(GameState::Waiting), m_gomoku(nullptr) {
}

GameRoom::~GameRoom() {
}

std::string GameRoom::Join(const std::string& playerId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    if (m_players.find(playerId) != m_players.end()) {
        return GetGameStateJson(playerId);
    }
    
    if (m_playerCount >= 2) {
        return "{\"error\": \"Room is full\", \"success\": false}";
    }
    
    PlayerInfo player;
    player.playerId = playerId;
    player.isReady = true;
    
    if (m_playerCount == 0) {
        player.color = PlayerColor::Black;
        m_player1Id = playerId;
    } else {
        player.color = PlayerColor::White;
        m_player2Id = playerId;
    }
    
    m_players[playerId] = player;
    m_playerCount++;
    
    if (m_playerCount == 2) {
        m_gameState = GameState::Playing;
        m_gomoku = std::make_unique<Gomoku>();
    }
    
    return GetGameStateJson(playerId);
}

std::string GameRoom::Leave(const std::string& playerId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_players.find(playerId);
    if (it == m_players.end()) {
        return "{\"error\": \"Player not in room\", \"success\": false}";
    }
    
    m_players.erase(it);
    m_playerCount--;
    
    if (playerId == m_player1Id) {
        m_player1Id = m_player2Id;
        m_player2Id = "";
    } else {
        m_player2Id = "";
    }
    
    if (m_playerCount == 0) {
        m_gameState = GameState::Waiting;
        m_gomoku.reset();
        m_player1Id = "";
        m_player2Id = "";
    } else {
        m_gameState = GameState::Waiting;
        m_gomoku.reset();
        
        if (!m_player1Id.empty()) {
            m_players[m_player1Id].color = PlayerColor::Black;
        }
    }
    
    return "{\"success\": true}";
}

std::string GameRoom::GetStatus(const std::string& playerId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    return GetGameStateJson(playerId);
}

std::string GameRoom::MakeMove(const std::string& playerId, int x, int y) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_players.find(playerId);
    if (it == m_players.end()) {
        return "{\"error\": \"Player not in room\", \"success\": false}";
    }
    
    if (m_gameState != GameState::Playing) {
        return "{\"error\": \"Game not started\", \"success\": false}";
    }
    
    PlayerColor currentTurn = GetCurrentTurn();
    if (it->second.color != currentTurn) {
        return "{\"error\": \"Not your turn\", \"success\": false}";
    }
    
    Piece piece = (it->second.color == PlayerColor::Black) ? Piece::Black : Piece::White;
    MoveResult result = m_gomoku->MakeMove(x, y, piece);
    
    if (!result.valid) {
        return "{\"error\": \"Invalid move\", \"success\": false}";
    }
    
    if (result.win) {
        m_gameState = GameState::Finished;
    }
    
    return GetGameStateJson(playerId);
}

std::string GameRoom::GetGameStateJson(const std::string& playerId) {
    std::ostringstream oss;
    oss << "{";
    oss << "\"success\": true,";
    oss << "\"roomId\": " << m_roomId << ",";
    oss << "\"playerCount\": " << m_playerCount << ",";
    
    if (m_gameState == GameState::Waiting) {
        oss << "\"gameState\": \"waiting\",";
    } else if (m_gameState == GameState::Playing) {
        oss << "\"gameState\": \"playing\",";
    } else {
        oss << "\"gameState\": \"finished\",";
    }
    
    auto it = m_players.find(playerId);
    if (it != m_players.end()) {
        oss << "\"yourColor\": \"" << ColorToString(it->second.color) << "\",";
    } else {
        oss << "\"yourColor\": \"none\",";
    }
    
    if (m_gameState == GameState::Playing || m_gameState == GameState::Finished) {
        PlayerColor currentTurn = GetCurrentTurn();
        oss << "\"currentTurn\": \"" << ColorToString(currentTurn) << "\",";
        
        oss << "\"board\": [";
        const auto& board = m_gomoku->GetBoard();
        for (int i = 0; i < Gomoku::BOARD_SIZE; i++) {
            oss << "[";
            for (int j = 0; j < Gomoku::BOARD_SIZE; j++) {
                std::string pieceStr;
                switch (board[i][j]) {
                    case Piece::Empty: pieceStr = "0"; break;
                    case Piece::Black: pieceStr = "1"; break;
                    case Piece::White: pieceStr = "2"; break;
                }
                oss << pieceStr;
                if (j < Gomoku::BOARD_SIZE - 1) oss << ",";
            }
            oss << "]";
            if (i < Gomoku::BOARD_SIZE - 1) oss << ",";
        }
        oss << "],";
        
        if (m_gameState == GameState::Finished) {
            PlayerColor winner = PieceToPlayerColor(m_gomoku->GetWinner());
            oss << "\"winner\": \"" << ColorToString(winner) << "\",";
        }
    }
    
    std::string result = oss.str();
    if (result.back() == ',') {
        result.pop_back();
    }
    result += "}";
    
    return result;
}

PlayerColor PieceToPlayerColor(Piece piece) {
    switch (piece) {
        case Piece::Black: return PlayerColor::Black;
        case Piece::White: return PlayerColor::White;
        default: return PlayerColor::None;
    }
}

PlayerColor GameRoom::GetCurrentTurn() {
    if (!m_gomoku) return PlayerColor::None;
    return PieceToPlayerColor(m_gomoku->GetCurrentPlayer());
}

std::string GameRoom::ColorToString(PlayerColor color) {
    switch (color) {
        case PlayerColor::Black: return "black";
        case PlayerColor::White: return "white";
        default: return "none";
    }
}

GameRoomManager::GameRoomManager() {
}

GameRoomManager& GameRoomManager::GetInstance() {
    static GameRoomManager instance;
    return instance;
}

std::string GameRoomManager::JoinRoom(const std::string& requestBody) {
    int roomId = ParseRoomId(requestBody);
    std::string playerId = ParsePlayerId(requestBody);
    
    if (roomId < 1 || roomId > 100) {
        return "{\"error\": \"Invalid room ID (must be 1-100)\", \"success\": false}";
    }
    
    if (playerId.empty()) {
        return "{\"error\": \"Player ID required\", \"success\": false}";
    }
    
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_rooms.find(roomId);
    if (it == m_rooms.end()) {
        m_rooms[roomId] = std::make_shared<GameRoom>(roomId);
    }
    
    return m_rooms[roomId]->Join(playerId);
}

std::string GameRoomManager::LeaveRoom(const std::string& requestBody) {
    int roomId = ParseRoomId(requestBody);
    std::string playerId = ParsePlayerId(requestBody);
    
    if (roomId < 1 || roomId > 100) {
        return "{\"error\": \"Invalid room ID\", \"success\": false}";
    }
    
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_rooms.find(roomId);
    if (it == m_rooms.end()) {
        return "{\"error\": \"Room not found\", \"success\": false}";
    }
    
    return it->second->Leave(playerId);
}

std::string GameRoomManager::GetGameStatus(const std::string& requestBody) {
    int roomId = ParseRoomId(requestBody);
    std::string playerId = ParsePlayerId(requestBody);
    
    if (roomId < 1 || roomId > 100) {
        return "{\"error\": \"Invalid room ID\", \"success\": false}";
    }
    
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_rooms.find(roomId);
    if (it == m_rooms.end()) {
        return "{\"error\": \"Room not found\", \"success\": false}";
    }
    
    return it->second->GetStatus(playerId);
}

std::string GameRoomManager::MakeMove(const std::string& requestBody) {
    int roomId = ParseRoomId(requestBody);
    std::string playerId = ParsePlayerId(requestBody);
    int x = -1, y = -1;
    
    if (!ParseMove(requestBody, x, y)) {
        return "{\"error\": \"Invalid move coordinates\", \"success\": false}";
    }
    
    if (roomId < 1 || roomId > 100) {
        return "{\"error\": \"Invalid room ID\", \"success\": false}";
    }
    
    std::lock_guard<std::mutex> lock(m_mutex);
    
    auto it = m_rooms.find(roomId);
    if (it == m_rooms.end()) {
        return "{\"error\": \"Room not found\", \"success\": false}";
    }
    
    return it->second->MakeMove(playerId, x, y);
}

int GameRoomManager::ParseRoomId(const std::string& requestBody) {
    size_t pos = requestBody.find("\"roomId\"");
    if (pos == std::string::npos) {
        pos = requestBody.find("roomId");
        if (pos == std::string::npos) return -1;
    }
    
    size_t colonPos = requestBody.find(":", pos);
    if (colonPos == std::string::npos) return -1;
    
    size_t start = requestBody.find_first_of("0123456789", colonPos);
    if (start == std::string::npos) return -1;
    
    size_t end = requestBody.find_first_not_of("0123456789", start);
    if (end == std::string::npos) end = requestBody.length();
    
    std::string idStr = requestBody.substr(start, end - start);
    try {
        return std::stoi(idStr);
    } catch (...) {
        return -1;
    }
}

std::string GameRoomManager::ParsePlayerId(const std::string& requestBody) {
    size_t pos = requestBody.find("\"playerId\"");
    if (pos == std::string::npos) {
        pos = requestBody.find("playerId");
        if (pos == std::string::npos) return "";
    }
    
    size_t quotePos = requestBody.find("\"", pos + 1);
    if (quotePos == std::string::npos) {
        size_t colonPos = requestBody.find(":", pos);
        if (colonPos == std::string::npos) return "";
        
        size_t start = colonPos + 1;
        while (start < requestBody.length() && (requestBody[start] == ' ' || requestBody[start] == '\"')) {
            start++;
        }
        
        size_t end = requestBody.find_first_of(",}\"", start);
        if (end == std::string::npos) end = requestBody.length();
        
        return requestBody.substr(start, end - start);
    }
    
    size_t start = quotePos + 1;
    size_t end = requestBody.find("\"", start);
    if (end == std::string::npos) return "";
    
    return requestBody.substr(start, end - start);
}

bool GameRoomManager::ParseMove(const std::string& requestBody, int& x, int& y) {
    size_t xPos = requestBody.find("\"x\"");
    if (xPos == std::string::npos) {
        xPos = requestBody.find("x");
        if (xPos == std::string::npos) return false;
    }
    
    size_t colonPos = requestBody.find(":", xPos);
    if (colonPos == std::string::npos) return false;
    
    size_t xStart = requestBody.find_first_of("-0123456789", colonPos);
    if (xStart == std::string::npos) return false;
    
    size_t xEnd = requestBody.find_first_not_of("-0123456789", xStart);
    if (xEnd == std::string::npos) xEnd = requestBody.length();
    
    try {
        x = std::stoi(requestBody.substr(xStart, xEnd - xStart));
    } catch (...) {
        return false;
    }
    
    size_t yPos = requestBody.find("\"y\"");
    if (yPos == std::string::npos) {
        yPos = requestBody.find("y");
        if (yPos == std::string::npos) return false;
    }
    
    colonPos = requestBody.find(":", yPos);
    if (colonPos == std::string::npos) return false;
    
    size_t yStart = requestBody.find_first_of("-0123456789", colonPos);
    if (yStart == std::string::npos) return false;
    
    size_t yEnd = requestBody.find_first_not_of("-0123456789", yStart);
    if (yEnd == std::string::npos) yEnd = requestBody.length();
    
    try {
        y = std::stoi(requestBody.substr(yStart, yEnd - yStart));
    } catch (...) {
        return false;
    }
    
    return true;
}
