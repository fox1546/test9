
#pragma once
#include <string>
#include <map>
#include <mutex>
#include <memory>
#include "Gomoku.h"

enum class PlayerColor {
    None,
    Black,
    White
};

enum class GameState {
    Waiting,
    Playing,
    Finished
};

struct PlayerInfo {
    std::string playerId;
    PlayerColor color;
    bool isReady;
    
    PlayerInfo() : color(PlayerColor::None), isReady(false) {}
};

class GameRoom {
public:
    GameRoom(int roomId);
    ~GameRoom();
    
    int GetRoomId() const { return m_roomId; }
    int GetPlayerCount() const { return m_playerCount; }
    GameState GetGameState() const { return m_gameState; }
    
    std::string Join(const std::string& playerId);
    std::string Leave(const std::string& playerId);
    std::string GetStatus(const std::string& playerId);
    std::string MakeMove(const std::string& playerId, int x, int y);
    
private:
    int m_roomId;
    int m_playerCount;
    GameState m_gameState;
    std::mutex m_mutex;
    std::unique_ptr<Gomoku> m_gomoku;
    
    std::map<std::string, PlayerInfo> m_players;
    std::string m_player1Id;
    std::string m_player2Id;
    
    std::string GetGameStateJson(const std::string& playerId);
    PlayerColor GetCurrentTurn();
    std::string ColorToString(PlayerColor color);
};

class GameRoomManager {
public:
    static GameRoomManager& GetInstance();
    
    std::string JoinRoom(const std::string& requestBody);
    std::string LeaveRoom(const std::string& requestBody);
    std::string GetGameStatus(const std::string& requestBody);
    std::string MakeMove(const std::string& requestBody);
    
private:
    GameRoomManager();
    ~GameRoomManager() = default;
    GameRoomManager(const GameRoomManager&) = delete;
    GameRoomManager& operator=(const GameRoomManager&) = delete;
    
    std::map<int, std::shared_ptr<GameRoom>> m_rooms;
    std::mutex m_mutex;
    
    int ParseRoomId(const std::string& requestBody);
    std::string ParsePlayerId(const std::string& requestBody);
    bool ParseMove(const std::string& requestBody, int& x, int& y);
};
