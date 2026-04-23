
#include "Gomoku.h"

Gomoku::Gomoku() {
    Reset();
}

Gomoku::~Gomoku() {
}

void Gomoku::Reset() {
    for (int i = 0; i < BOARD_SIZE; i++) {
        for (int j = 0; j < BOARD_SIZE; j++) {
            m_board[i][j] = Piece::Empty;
        }
    }
    m_currentPlayer = Piece::Black;
    m_winner = Piece::Empty;
    m_gameOver = false;
}

MoveResult Gomoku::MakeMove(int x, int y, Piece piece) {
    MoveResult result;
    
    if (m_gameOver) {
        return result;
    }
    
    if (x < 0 || x >= BOARD_SIZE || y < 0 || y >= BOARD_SIZE) {
        return result;
    }
    
    if (m_board[x][y] != Piece::Empty) {
        return result;
    }
    
    if (piece != m_currentPlayer) {
        return result;
    }
    
    m_board[x][y] = piece;
    result.valid = true;
    
    if (CheckWin(x, y, piece)) {
        result.win = true;
        result.winX = x;
        result.winY = y;
        m_winner = piece;
        m_gameOver = true;
    } else {
        m_currentPlayer = (m_currentPlayer == Piece::Black) ? Piece::White : Piece::Black;
    }
    
    return result;
}

Piece Gomoku::GetPiece(int x, int y) const {
    if (x < 0 || x >= BOARD_SIZE || y < 0 || y >= BOARD_SIZE) {
        return Piece::Empty;
    }
    return m_board[x][y];
}

bool Gomoku::CheckWin(int x, int y, Piece piece) {
    int directions[4][2] = {
        {0, 1},
        {1, 0},
        {1, 1},
        {1, -1}
    };
    
    for (int i = 0; i < 4; i++) {
        int dx = directions[i][0];
        int dy = directions[i][1];
        
        int count = 1;
        count += CountInDirection(x, y, dx, dy, piece);
        count += CountInDirection(x, y, -dx, -dy, piece);
        
        if (count >= 5) {
            return true;
        }
    }
    
    return false;
}

int Gomoku::CountInDirection(int x, int y, int dx, int dy, Piece piece) {
    int count = 0;
    int nx = x + dx;
    int ny = y + dy;
    
    while (nx >= 0 && nx < BOARD_SIZE && ny >= 0 && ny < BOARD_SIZE) {
        if (m_board[nx][ny] == piece) {
            count++;
            nx += dx;
            ny += dy;
        } else {
            break;
        }
    }
    
    return count;
}
