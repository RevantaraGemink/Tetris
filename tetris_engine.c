#include "tetris_engine.h"
#include <stdlib.h>
#include <string.h>

static void shuffle_bag(TetrisGame_t *game) {
    for (uint8_t i = 0; i < TETROMINO_COUNT; i++) {
        game->bag[i] = i;
    }
    for (int i = TETROMINO_COUNT - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        uint8_t tmp = game->bag[i];
        game->bag[i] = game->bag[j];
        game->bag[j] = tmp;
    }
    game->bag_index = 0;
}

static uint8_t next_from_bag(TetrisGame_t *game) {
    if (game->bag_index >= TETROMINO_COUNT) {
        shuffle_bag(game);
    }
    return game->bag[game->bag_index++];
}

static uint32_t calc_drop_interval(uint32_t level) {
    /* interval(L) = 1000 * 0.8^(L - 1) ms */
    double interval = 1000.0;
    for (uint32_t i = 1; i < level; i++) {
        interval *= 0.8;
    }
    if (interval < 50.0) {
        interval = 50.0;
    }
    return (uint32_t)interval;
}

static bool check_collision(const TetrisGame_t *game, uint8_t type, uint8_t rot, int8_t px, int8_t py) {
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (TETROMINO_SHAPES[type][rot][r][c] == 0) {
                continue;
            }
            int nx = px + c;
            int ny = py + r;
            if (nx < 0 || nx >= BOARD_WIDTH || ny >= BOARD_HEIGHT) {
                return true;
            }
            if (ny >= 0 && game->board[ny][nx] != 0) {
                return true;
            }
        }
    }
    return false;
}

static void spawn_piece(TetrisGame_t *game, uint8_t type) {
    game->current.type = type;
    game->current.rot  = 0;
    game->current.x    = 3;
    game->current.y    = 0;

    if (check_collision(game, game->current.type, game->current.rot, game->current.x, game->current.y)) {
        game->state = STATE_GAMEOVER;
    }
    game->dirty = true;
}

static void clear_full_lines(TetrisGame_t *game) {
    static const uint32_t line_scores[5] = {0, 100, 300, 500, 800};
    uint32_t cleared = 0;

    for (int y = BOARD_HEIGHT - 1; y >= 0; y--) {
        bool full = true;
        for (int x = 0; x < BOARD_WIDTH; x++) {
            if (game->board[y][x] == 0) {
                full = false;
                break;
            }
        }
        if (full) {
            cleared++;
            for (int row = y; row > 0; row--) {
                memcpy(game->board[row], game->board[row - 1], BOARD_WIDTH);
            }
            memset(game->board[0], 0, BOARD_WIDTH);
            y++; /* Periksa baris yang baru turun ke indeks y */
        }
    }

    if (cleared > 0) {
        if (cleared > 4) cleared = 4;
        game->score += line_scores[cleared] * game->level;
        game->lines += cleared;
        uint32_t new_level = (game->lines / 10) + 1;
        if (new_level != game->level) {
            game->level = new_level;
            game->drop_interval_ms = calc_drop_interval(game->level);
        }
    }
}

static void lock_piece(TetrisGame_t *game) {
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (TETROMINO_SHAPES[game->current.type][game->current.rot][r][c]) {
                int bx = game->current.x + c;
                int by = game->current.y + r;
                if (by >= 0 && by < BOARD_HEIGHT && bx >= 0 && bx < BOARD_WIDTH) {
                    game->board[by][bx] = game->current.type + 1;
                }
            }
        }
    }

    clear_full_lines(game);
    game->hold_used = false;

    uint8_t next = game->next_piece;
    game->next_piece = next_from_bag(game);
    spawn_piece(game, next);
}

static bool move_piece(TetrisGame_t *game, int8_t dx, int8_t dy) {
    if (!check_collision(game, game->current.type, game->current.rot,
                         game->current.x + dx, game->current.y + dy)) {
        game->current.x += dx;
        game->current.y += dy;
        game->dirty = true;
        return true;
    }
    return false;
}

static void rotate_piece_cw(TetrisGame_t *game) {
    /* Wall kick horizontal berurutan: 0, -1, +1, -2, +2 */
    static const int8_t kicks[5] = {0, -1, 1, -2, 2};
    uint8_t next_rot = (game->current.rot + 1) & 0x03;

    for (int i = 0; i < 5; i++) {
        int8_t test_x = game->current.x + kicks[i];
        if (!check_collision(game, game->current.type, next_rot, test_x, game->current.y)) {
            game->current.rot = next_rot;
            game->current.x   = test_x;
            game->dirty = true;
            return;
        }
    }
}

static void hard_drop(TetrisGame_t *game) {
    while (move_piece(game, 0, 1)) {
        /* Turun hingga menyentuh dasar atau blok lain */
    }
    lock_piece(game);
}

static void hold_current_piece(TetrisGame_t *game) {
    if (game->hold_used) {
        return;
    }
    game->hold_used = true;

    if (game->hold_piece < 0) {
        game->hold_piece = (int8_t)game->current.type;
        uint8_t next = game->next_piece;
        game->next_piece = next_from_bag(game);
        spawn_piece(game, next);
    } else {
        uint8_t swapped = (uint8_t)game->hold_piece;
        game->hold_piece = (int8_t)game->current.type;
        spawn_piece(game, swapped);
    }
}

void Tetris_Init(TetrisGame_t *game, uint32_t seed) {
    srand(seed);
    memset(game, 0, sizeof(*game));
    game->state = STATE_MENU;
    game->hold_piece = -1;
    game->level = 1;
    game->drop_interval_ms = calc_drop_interval(1);
    game->bag_index = TETROMINO_COUNT;
    game->dirty = true;
}

void Tetris_Reset(TetrisGame_t *game) {
    memset(game->board, 0, sizeof(game->board));
    game->score = 0;
    game->lines = 0;
    game->level = 1;
    game->drop_interval_ms = calc_drop_interval(1);
    game->hold_piece = -1;
    game->hold_used = false;
    shuffle_bag(game);

    uint8_t first = next_from_bag(game);
    game->next_piece = next_from_bag(game);
    game->state = STATE_PLAYING;
    spawn_piece(game, first);
}

void Tetris_HandleInput(TetrisGame_t *game, GameInput_t input) {
    if (input == INPUT_NONE) {
        return;
    }

    switch (game->state) {
        case STATE_MENU:
            if (input == INPUT_START) {
                Tetris_Reset(game);
            }
            break;

        case STATE_PLAYING:
            switch (input) {
                case INPUT_LEFT:   move_piece(game, -1, 0); break;
                case INPUT_RIGHT:  move_piece(game, 1, 0);  break;
                case INPUT_DOWN:   Tetris_GravityTick(game); break;
                case INPUT_UP:     hard_drop(game);         break;
                case INPUT_A:      rotate_piece_cw(game);   break;
                case INPUT_B:      hold_current_piece(game); break;
                case INPUT_START:
                    game->state = STATE_PAUSE;
                    game->dirty = true;
                    break;
                case INPUT_SELECT:
                    Tetris_Reset(game);
                    break;
                default: break;
            }
            break;

        case STATE_PAUSE:
            if (input == INPUT_START) {
                game->state = STATE_PLAYING;
                game->dirty = true;
            } else if (input == INPUT_SELECT) {
                Tetris_Reset(game);
            }
            break;

        case STATE_GAMEOVER:
            if (input == INPUT_START) {
                game->state = STATE_MENU;
                game->dirty = true;
            } else if (input == INPUT_SELECT) {
                Tetris_Reset(game);
            }
            break;
    }
}

void Tetris_GravityTick(TetrisGame_t *game) {
    if (game->state != STATE_PLAYING) {
        return;
    }
    if (!move_piece(game, 0, 1)) {
        lock_piece(game);
    }
}

int8_t Tetris_GetGhostY(const TetrisGame_t *game) {
    int8_t gy = game->current.y;
    while (!check_collision(game, game->current.type, game->current.rot, game->current.x, gy + 1)) {
        gy++;
    }
    return gy;
}
