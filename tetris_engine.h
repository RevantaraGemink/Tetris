#ifndef TETRIS_ENGINE_H
#define TETRIS_ENGINE_H

#include <stdint.h>
#include <stdbool.h>
#include "tetris_bloklar.h"

#define BOARD_WIDTH  10
#define BOARD_HEIGHT 20

typedef enum {
    STATE_MENU = 0,
    STATE_PLAYING,
    STATE_PAUSE,
    STATE_GAMEOVER
} GameState_t;

typedef enum {
    INPUT_NONE = 0,
    INPUT_UP,       /* Hard Drop */
    INPUT_DOWN,     /* Soft Drop */
    INPUT_LEFT,     /* Geser Kiri */
    INPUT_RIGHT,    /* Geser Kanan */
    INPUT_A,        /* Rotasi Searah Jarum Jam */
    INPUT_B,        /* Hold Piece */
    INPUT_START,    /* Start / Pause */
    INPUT_SELECT    /* Reset */
} GameInput_t;

typedef struct {
    uint8_t type;
    uint8_t rot;
    int8_t  x;
    int8_t  y;
} ActivePiece_t;

typedef struct {
    GameState_t state;
    uint8_t board[BOARD_HEIGHT][BOARD_WIDTH]; /* 0 = kosong, 1..7 = tipe+1 */
    ActivePiece_t current;
    uint8_t next_piece;
    int8_t  hold_piece;     /* -1 jika belum ada */
    bool    hold_used;

    uint8_t bag[TETROMINO_COUNT];
    uint8_t bag_index;

    uint32_t score;
    uint32_t lines;
    uint32_t level;
    uint32_t drop_interval_ms;

    bool dirty;             /* Penanda tampilan perlu di-refresh */
} TetrisGame_t;

void Tetris_Init(TetrisGame_t *game, uint32_t seed);
void Tetris_Reset(TetrisGame_t *game);
void Tetris_HandleInput(TetrisGame_t *game, GameInput_t input);
void Tetris_GravityTick(TetrisGame_t *game);
int8_t Tetris_GetGhostY(const TetrisGame_t *game);

#endif /* TETRIS_ENGINE_H */
