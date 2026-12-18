#include <windows.h>
#include <stdio.h>
#include <time.h>
#include "tetris_engine.h"

/* Skala 4x dari layar TFT ST7735 160x128 -> Jendela 640x512 piksel */
#define SCALE 4
#define TFT_W 160
#define TFT_H 128
#define WIN_W (TFT_W * SCALE)
#define WIN_H (TFT_H * SCALE)

static TetrisGame_t g_game;
static DWORD g_last_gravity = 0;

static const COLORREF PIECE_COLORS[TETROMINO_COUNT] = {
    RGB(0, 220, 240),   /* I - Cyan */
    RGB(40, 100, 245),  /* J - Biru */
    RGB(245, 145, 30),  /* L - Oranye */
    RGB(245, 220, 40),  /* O - Kuning */
    RGB(50, 215, 75),   /* S - Hijau */
    RGB(175, 65, 235),  /* T - Ungu */
    RGB(235, 55, 65)    /* Z - Merah */
};

static void draw_filled_rect(HDC hdc, int x, int y, int w, int h, COLORREF color) {
    RECT rc = {x, y, x + w, y + h};
    HBRUSH br = CreateSolidBrush(color);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

static void draw_outline_rect(HDC hdc, int x, int y, int w, int h, COLORREF color) {
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ old_pen = SelectObject(hdc, pen);
    HGDIOBJ old_br  = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, x, y, x + w, y + h);
    SelectObject(hdc, old_br);
    SelectObject(hdc, old_pen);
    DeleteObject(pen);
}

static void draw_cell(HDC hdc, int px, int py, int size, COLORREF color, int is_ghost) {
    if (is_ghost) {
        draw_outline_rect(hdc, px + 1, py + 1, size - 2, size - 2, color);
        return;
    }
    draw_filled_rect(hdc, px, py, size, size, color);
    draw_outline_rect(hdc, px, py, size, size, RGB(20, 20, 30));
    /* Efek bevel tipis di bagian dalam balok */
    draw_outline_rect(hdc, px + 2, py + 2, size - 4, size - 4, RGB(240, 240, 240));
}

static void draw_preview_box(HDC hdc, int box_x, int box_y, int type_idx) {
    int cell = 4 * SCALE; /* 16 px per sel (4x4 = 64x64 px -> 16x16 TFT px) */
    draw_filled_rect(hdc, box_x, box_y, 26 * SCALE, 26 * SCALE, RGB(18, 20, 30));
    draw_outline_rect(hdc, box_x, box_y, 26 * SCALE, 26 * SCALE, RGB(90, 100, 125));

    if (type_idx < 0 || type_idx >= TETROMINO_COUNT) {
        return;
    }
    int ox = box_x + 5 * SCALE;
    int oy = box_y + 5 * SCALE;
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (TETROMINO_SHAPES[type_idx][0][r][c]) {
                draw_cell(hdc, ox + c * cell, oy + r * cell, cell, PIECE_COLORS[type_idx], 0);
            }
        }
    }
}

static void draw_text_center(HDC hdc, int cx, int y, const char *txt, COLORREF color, int font_h) {
    HFONT font = CreateFontA(font_h, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                             ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    HGDIOBJ old_font = SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);

    SIZE sz;
    GetTextExtentPoint32A(hdc, txt, (int)strlen(txt), &sz);
    TextOutA(hdc, cx - sz.cx / 2, y, txt, (int)strlen(txt));

    SelectObject(hdc, old_font);
    DeleteObject(font);
}

static void draw_text_left(HDC hdc, int x, int y, const char *txt, COLORREF color, int font_h) {
    HFONT font = CreateFontA(font_h, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                             ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    HGDIOBJ old_font = SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    TextOutA(hdc, x, y, txt, (int)strlen(txt));
    SelectObject(hdc, old_font);
    DeleteObject(font);
}

static void render_frame(HDC hdc) {
    /* Latar belakang utama */
    draw_filled_rect(hdc, 0, 0, WIN_W, WIN_H, RGB(12, 14, 22));

    if (g_game.state == STATE_MENU) {
        draw_outline_rect(hdc, 24, 24, WIN_W - 48, WIN_H - 48, RGB(0, 200, 230));
        draw_text_center(hdc, WIN_W / 2, 70, "TETRIS HANDHELD", RGB(0, 220, 240), 36);
        draw_text_center(hdc, WIN_W / 2, 115, "STM32F411 - Simulasi TFT ST7735", RGB(180, 190, 210), 18);

        draw_text_center(hdc, WIN_W / 2, 190, "KONTROL SIMULASI:", RGB(245, 220, 40), 20);
        draw_text_center(hdc, WIN_W / 2, 225, "A / D / Panah Kiri-Kanan : Geser", RGB(230, 235, 245), 18);
        draw_text_center(hdc, WIN_W / 2, 252, "S / Panah Bawah          : Soft Drop", RGB(230, 235, 245), 18);
        draw_text_center(hdc, WIN_W / 2, 279, "W / Panah Atas           : Hard Drop", RGB(230, 235, 245), 18);
        draw_text_center(hdc, WIN_W / 2, 306, "J / Spasi (Tombol A)     : Rotasi", RGB(230, 235, 245), 18);
        draw_text_center(hdc, WIN_W / 2, 333, "K / C     (Tombol B)     : Hold Piece", RGB(230, 235, 245), 18);
        draw_text_center(hdc, WIN_W / 2, 360, "P / Enter (START) | R (SELECT/Reset)", RGB(230, 235, 245), 18);

        draw_text_center(hdc, WIN_W / 2, 425, "Tekan [ENTER] atau [P] untuk Mulai", RGB(50, 220, 90), 22);
        return;
    }

    /* Panel Kiri (x: 0..49 TFT -> 0..196 px): HOLD, LEVEL, LINES */
    draw_text_center(hdc, 25 * SCALE, 10 * SCALE, "HOLD", RGB(200, 210, 230), 18);
    draw_preview_box(hdc, 12 * SCALE, 18 * SCALE, g_game.hold_piece);

    char buf[32];
    snprintf(buf, sizeof(buf), "LEVEL: %02u", g_game.level);
    draw_text_left(hdc, 8 * SCALE, 62 * SCALE, buf, RGB(245, 220, 40), 18);
    snprintf(buf, sizeof(buf), "LINES: %03u", g_game.lines);
    draw_text_left(hdc, 8 * SCALE, 74 * SCALE, buf, RGB(180, 220, 255), 18);

    /* Playfield Tengah (x: 50..109, y: 4..123 TFT -> 60x120 TFT px, cell 6x6 TFT = 24x24 px) */
    int pf_x = 50 * SCALE;
    int pf_y = 4 * SCALE;
    int cell = 6 * SCALE;
    int pf_w = BOARD_WIDTH * cell;
    int pf_h = BOARD_HEIGHT * cell;

    draw_filled_rect(hdc, pf_x, pf_y, pf_w, pf_h, RGB(8, 10, 16));
    draw_outline_rect(hdc, pf_x - 2, pf_y - 2, pf_w + 4, pf_h + 4, RGB(120, 135, 165));

    /* Grid tipis di dalam arena */
    for (int x = 1; x < BOARD_WIDTH; x++) {
        HPEN gpen = CreatePen(PS_SOLID, 1, RGB(24, 28, 40));
        HGDIOBJ oldp = SelectObject(hdc, gpen);
        MoveToEx(hdc, pf_x + x * cell, pf_y, NULL);
        LineTo(hdc, pf_x + x * cell, pf_y + pf_h);
        SelectObject(hdc, oldp);
        DeleteObject(gpen);
    }
    for (int y = 1; y < BOARD_HEIGHT; y++) {
        HPEN gpen = CreatePen(PS_SOLID, 1, RGB(24, 28, 40));
        HGDIOBJ oldp = SelectObject(hdc, gpen);
        MoveToEx(hdc, pf_x, pf_y + y * cell, NULL);
        LineTo(hdc, pf_x + pf_w, pf_y + y * cell);
        SelectObject(hdc, oldp);
        DeleteObject(gpen);
    }

    /* Blok terkunci di papan */
    for (int y = 0; y < BOARD_HEIGHT; y++) {
        for (int x = 0; x < BOARD_WIDTH; x++) {
            uint8_t val = g_game.board[y][x];
            if (val > 0 && val <= TETROMINO_COUNT) {
                draw_cell(hdc, pf_x + x * cell, pf_y + y * cell, cell, PIECE_COLORS[val - 1], 0);
            }
        }
    }

    /* Ghost piece */
    int8_t ghost_y = Tetris_GetGhostY(&g_game);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (TETROMINO_SHAPES[g_game.current.type][g_game.current.rot][r][c]) {
                int bx = g_game.current.x + c;
                int by = ghost_y + r;
                if (by >= 0 && by < BOARD_HEIGHT && bx >= 0 && bx < BOARD_WIDTH) {
                    draw_cell(hdc, pf_x + bx * cell, pf_y + by * cell, cell,
                              PIECE_COLORS[g_game.current.type], 1);
                }
            }
        }
    }

    /* Balok aktif */
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (TETROMINO_SHAPES[g_game.current.type][g_game.current.rot][r][c]) {
                int bx = g_game.current.x + c;
                int by = g_game.current.y + r;
                if (by >= 0 && by < BOARD_HEIGHT && bx >= 0 && bx < BOARD_WIDTH) {
                    draw_cell(hdc, pf_x + bx * cell, pf_y + by * cell, cell,
                              PIECE_COLORS[g_game.current.type], 0);
                }
            }
        }
    }

    /* Panel Kanan (x: 110..159 TFT): NEXT & SCORE */
    draw_text_center(hdc, 135 * SCALE, 10 * SCALE, "NEXT", RGB(200, 210, 230), 18);
    draw_preview_box(hdc, 122 * SCALE, 18 * SCALE, g_game.next_piece);

    draw_text_left(hdc, 116 * SCALE, 62 * SCALE, "SCORE:", RGB(200, 210, 230), 18);
    snprintf(buf, sizeof(buf), "%07u", g_game.score);
    draw_text_left(hdc, 116 * SCALE, 72 * SCALE, buf, RGB(50, 225, 110), 20);

    /* Overlay PAUSE atau GAME OVER */
    if (g_game.state == STATE_PAUSE) {
        draw_filled_rect(hdc, pf_x + 12, WIN_H / 2 - 40, pf_w - 24, 80, RGB(20, 24, 38));
        draw_outline_rect(hdc, pf_x + 12, WIN_H / 2 - 40, pf_w - 24, 80, RGB(245, 220, 40));
        draw_text_center(hdc, pf_x + pf_w / 2, WIN_H / 2 - 22, "PAUSE", RGB(245, 220, 40), 24);
        draw_text_center(hdc, pf_x + pf_w / 2, WIN_H / 2 + 8, "Tekan P / Enter", RGB(220, 225, 235), 14);
    } else if (g_game.state == STATE_GAMEOVER) {
        draw_filled_rect(hdc, pf_x + 8, WIN_H / 2 - 50, pf_w - 16, 100, RGB(35, 12, 16));
        draw_outline_rect(hdc, pf_x + 8, WIN_H / 2 - 50, pf_w - 16, 100, RGB(235, 55, 65));
        draw_text_center(hdc, pf_x + pf_w / 2, WIN_H / 2 - 32, "GAME OVER", RGB(245, 80, 90), 22);
        draw_text_center(hdc, pf_x + pf_w / 2, WIN_H / 2, "R: Reset", RGB(230, 235, 245), 15);
        draw_text_center(hdc, pf_x + pf_w / 2, WIN_H / 2 + 20, "P: Menu", RGB(230, 235, 245), 15);
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            SetTimer(hwnd, 1, 16, NULL);
            g_last_gravity = GetTickCount();
            return 0;

        case WM_KEYDOWN: {
            GameInput_t in = INPUT_NONE;
            switch (wParam) {
                case VK_LEFT:  case 'A': in = INPUT_LEFT;   break;
                case VK_RIGHT: case 'D': in = INPUT_RIGHT;  break;
                case VK_DOWN:  case 'S': in = INPUT_DOWN;   break;
                case VK_UP:    case 'W': in = INPUT_UP;     break;
                case VK_SPACE: case 'J': in = INPUT_A;      break;
                case 'K':      case 'C': in = INPUT_B;      break;
                case VK_RETURN:case 'P': in = INPUT_START;  break;
                case 'R':                in = INPUT_SELECT; break;
                case VK_ESCAPE:case 'Q': PostQuitMessage(0); return 0;
            }
            if (in != INPUT_NONE) {
                Tetris_HandleInput(&g_game, in);
                if (g_game.state == STATE_MENU || in == INPUT_SELECT) {
                    g_last_gravity = GetTickCount();
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_TIMER: {
            DWORD now = GetTickCount();
            if (g_game.state == STATE_PLAYING && (now - g_last_gravity) >= g_game.drop_interval_ms) {
                Tetris_GravityTick(&g_game);
                g_last_gravity = now;
            }
            if (g_game.dirty) {
                InvalidateRect(hwnd, NULL, FALSE);
                g_game.dirty = false;
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            HDC memdc = CreateCompatibleDC(hdc);
            HBITMAP membmp = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
            HGDIOBJ oldbmp = SelectObject(memdc, membmp);

            render_frame(memdc);
            BitBlt(hdc, 0, 0, WIN_W, WIN_H, memdc, 0, 0, SRCCOPY);

            SelectObject(memdc, oldbmp);
            DeleteObject(membmp);
            DeleteDC(memdc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int main(void) {
    Tetris_Init(&g_game, (uint32_t)time(NULL));

    WNDCLASSA wc = {0};
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = GetModuleHandle(NULL);
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "TetrisSimClass";

    if (!RegisterClassA(&wc)) {
        return 1;
    }

    RECT wr = {0, 0, WIN_W, WIN_H};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&wr, style, FALSE);

    HWND hwnd = CreateWindowExA(
        0, "TetrisSimClass", "Tetris Handheld - Simulasi ST7735 (160x128)",
        style, CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        NULL, NULL, wc.hInstance, NULL
    );

    if (!hwnd) {
        return 1;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    return 0;
}
