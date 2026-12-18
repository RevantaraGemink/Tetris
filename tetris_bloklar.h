#ifndef TETRIS_BLOKLAR_H
#define TETRIS_BLOKLAR_H

#include <stdint.h>

#define TETROMINO_COUNT 7

typedef enum {
    TETRO_I = 0,
    TETRO_J = 1,
    TETRO_L = 2,
    TETRO_O = 3,
    TETRO_S = 4,
    TETRO_T = 5,
    TETRO_Z = 6
} TetrominoType_t;

/* Setiap bentuk disimpan dalam matriks 4x4 untuk 4 orientasi rotasi (0..3) */
extern const uint8_t TETROMINO_SHAPES[TETROMINO_COUNT][4][4][4];
extern const char TETROMINO_CHARS[TETROMINO_COUNT];

#endif /* TETRIS_BLOKLAR_H */
