
#pragma once

enum class Piece {
    Empty = 0,
    Black = 1,
    White = 2
};

struct MoveResult {
    bool valid;
    bool win;
    int winX;
    int winY;
    
    MoveResult() : valid(false), win(false), winX(-1), winY(-1) {}
};

class Gomoku {
public:
    static const int BOARD_SIZE = 15;
    
    Gomoku();
    ~Gomoku();
    
    void Reset();
    MoveResult MakeMove(int x, int y, Piece piece);
    
    Piece GetPiece(int x, int y) const;
    Piece GetCurrentPlayer() const { return m_currentPlayer; }
    Piece GetWinner() const { return m_winner; }
    const Piece(*GetBoard() const)[BOARD_SIZE] { return m_board; }
    bool IsGameOver() const { return m_gameOver; }
    
private:
    Piece m_board[BOARD_SIZE][BOARD_SIZE];
    Piece m_currentPlayer;
    Piece m_winner;
    bool m_gameOver;
    
    bool CheckWin(int x, int y, Piece piece);
    int CountInDirection(int x, int y, int dx, int dy, Piece piece);
};
