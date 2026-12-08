/*
 * ============================================================================
 *  SUPER MARIO C++ — ZERO-DEPENDENCY TERMINAL EDITION (ROUND 2 CHAMPIONSHIP)
 *  Compiled & Tested: Standard C++17 (No external libraries, no external assets)
 * ============================================================================
 *  HOW TO COMPILE & RUN:
 *   Linux / macOS / Termux:
 *     g++ -std=c++17 -O3 super_mario.cpp -o super_mario && ./super_mario
 *   Windows (MinGW / MSVC):
 *     g++ -std=c++17 -O3 super_mario.cpp -o super_mario.exe && super_mario.exe
 *     (or: cl /std:c++17 /O2 super_mario.cpp)
 *
 *  CONTROLS:
 *   A / D  or  Left / Right Arrows : Move & Build Sprint Momentum
 *   W / Space / Up Arrow           : Jump (Hold for higher jump!)
 *   S / Down Arrow                 : Crouch (when Super/Fire)
 *   F / Enter / J                  : Throw Fireball (when Fire Mario)
 *   P                              : Pause / Resume
 *   R                              : Restart Current Stage
 *   Q / Esc                        : Quit Game
 * ============================================================================
 */

#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <chrono>
#include <thread>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
  #include <conio.h>
#else
  #include <unistd.h>
  #include <termios.h>
  #include <fcntl.h>
  #include <sys/ioctl.h>
  #include <sys/select.h>
#endif

// ============================================================================
// 1. CROSS-PLATFORM TERMINAL & INPUT ABSTRACTION
// ============================================================================
class Terminal {
public:
    static constexpr int SCREEN_W = 96;   // Columns
    static constexpr int SCREEN_H = 26;   // Rows (52 vertical sub-pixels via half-blocks!)
    static constexpr int PIXEL_H  = SCREEN_H * 2;

private:
#ifdef _WIN32
    HANDLE hOut;
    DWORD origOutMode;
    bool hasVT;
#else
    struct termios origTermios;
    bool termiosSaved = false;
#endif
    std::string frameBuffer;

public:
    Terminal() {
#ifdef _WIN32
        hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        GetConsoleMode(hOut, &origOutMode);
        DWORD mode = origOutMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN;
        hasVT = SetConsoleMode(hOut, mode);
        SetConsoleOutputCP(65001);
        CONSOLE_CURSOR_INFO cursorInfo;
        GetConsoleCursorInfo(hOut, &cursorInfo);
        cursorInfo.bVisible = FALSE;
        SetConsoleCursorInfo(hOut, &cursorInfo);
#else
        if (tcgetattr(STDIN_FILENO, &origTermios) == 0) {
            termiosSaved = true;
            struct termios raw = origTermios;
            raw.c_lflag &= ~(ECHO | ICANON | ISIG);
            raw.c_iflag &= ~(IXON | ICRNL);
            raw.c_cc[VMIN] = 0;
            raw.c_cc[VTIME] = 0;
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
        }
        std::cout << "\033[?25l\033[2J" << std::flush;
#endif
        frameBuffer.reserve(SCREEN_W * SCREEN_H * 36);
    }

    ~Terminal() {
#ifdef _WIN32
        CONSOLE_CURSOR_INFO cursorInfo;
        GetConsoleCursorInfo(hOut, &cursorInfo);
        cursorInfo.bVisible = TRUE;
        SetConsoleCursorInfo(hOut, &cursorInfo);
        SetConsoleMode(hOut, origOutMode);
#else
        std::cout << "\033[0m\033[?25h\033[2J\033[H" << std::flush;
        if (termiosSaved) {
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &origTermios);
        }
#endif
    }

    struct InputState {
        bool left = false;
        bool right = false;
        bool up = false;
        bool down = false;
        bool fire = false;
        bool pause = false;
        bool restart = false;
        bool quit = false;
        bool anyKey = false;
    };

    int holdLeft = 0;
    int holdRight = 0;
    int holdUp = 0;
    int holdDown = 0;

    InputState pollInput() {
        InputState state;
        auto processChar = [&](char c) {
            state.anyKey = true;
            if (c == 'a' || c == 'A') holdLeft = 7;
            else if (c == 'd' || c == 'D') holdRight = 7;
            else if (c == 'w' || c == 'W' || c == ' ') holdUp = 6;
            else if (c == 's' || c == 'S') holdDown = 6;
            else if (c == 'f' || c == 'F' || c == 'j' || c == 'J' || c == '\r' || c == '\n') state.fire = true;
            else if (c == 'p' || c == 'P') state.pause = true;
            else if (c == 'r' || c == 'R') state.restart = true;
            else if (c == 'q' || c == 'Q') state.quit = true;
        };

#ifdef _WIN32
        HWND fg = GetForegroundWindow();
        HWND cw = GetConsoleWindow();
        if (fg == cw && cw != nullptr) {
            if (GetAsyncKeyState(VK_LEFT) & 0x8000 || GetAsyncKeyState('A') & 0x8000) holdLeft = 2;
            if (GetAsyncKeyState(VK_RIGHT) & 0x8000 || GetAsyncKeyState('D') & 0x8000) holdRight = 2;
            if (GetAsyncKeyState(VK_UP) & 0x8000 || GetAsyncKeyState('W') & 0x8000 || GetAsyncKeyState(VK_SPACE) & 0x8000) holdUp = 2;
            if (GetAsyncKeyState(VK_DOWN) & 0x8000 || GetAsyncKeyState('S') & 0x8000) holdDown = 2;
        }
        while (_kbhit()) {
            int ch = _getch();
            if (ch == 0 || ch == 224) {
                int ext = _getch();
                state.anyKey = true;
                if (ext == 75) holdLeft = 7;
                else if (ext == 77) holdRight = 7;
                else if (ext == 72) holdUp = 6;
                else if (ext == 80) holdDown = 6;
            } else if (ch == 27) {
                state.quit = true;
            } else {
                processChar(static_cast<char>(ch));
            }
        }
#else
        char buf[64];
        ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
        for (ssize_t i = 0; i < n; ++i) {
            if (buf[i] == '\033') {
                if (i + 2 < n && buf[i + 1] == '[') {
                    state.anyKey = true;
                    if (buf[i + 2] == 'D') holdLeft = 7;
                    else if (buf[i + 2] == 'C') holdRight = 7;
                    else if (buf[i + 2] == 'A') holdUp = 6;
                    else if (buf[i + 2] == 'B') holdDown = 6;
                    i += 2;
                } else {
                    state.quit = true;
                }
            } else {
                processChar(buf[i]);
            }
        }
#endif
        if (holdLeft > 0)  { state.left = true;  --holdLeft; }
        if (holdRight > 0) { state.right = true; --holdRight; }
        if (holdUp > 0)    { state.up = true;    --holdUp; }
        if (holdDown > 0)  { state.down = true;  --holdDown; }
        return state;
    }

    void present(const std::string& renderedFrame) {
        std::cout << "\033[H" << renderedFrame << std::flush;
    }
};

// ============================================================================
// 2. COLOR & DOUBLE-VERTICAL-RESOLUTION PIXEL CANVAS
// ============================================================================
struct RGB {
    uint8_t r, g, b;
    bool operator==(const RGB& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const RGB& o) const { return !(*this == o); }
};

namespace Palette {
    constexpr RGB SKY_BLUE      = {92, 148, 252};
    constexpr RGB UNDERGROUND   = {12, 12, 24};
    constexpr RGB CASTLE_BG     = {28, 10, 14};
    constexpr RGB CLOUD_WHITE   = {252, 252, 252};
    constexpr RGB CLOUD_SHADE   = {188, 212, 252};
    constexpr RGB HILL_GREEN    = {0, 168, 0};
    constexpr RGB HILL_DARK     = {0, 112, 0};
    constexpr RGB BUSH_GREEN    = {88, 216, 84};
    constexpr RGB GROUND_TOP    = {228, 92, 16};
    constexpr RGB GROUND_DARK   = {136, 40, 0};
    constexpr RGB GROUND_UG     = {32, 112, 168};
    constexpr RGB GROUND_UG_DK  = {16, 56, 96};
    constexpr RGB BRICK_RED     = {200, 76, 12};
    constexpr RGB BRICK_LINE    = {96, 28, 0};
    constexpr RGB QUESTION_GOLD = {252, 188, 60};
    constexpr RGB QUESTION_DARK = {180, 104, 16};
    constexpr RGB USED_BROWN    = {136, 112, 88};
    constexpr RGB PIPE_LIGHT    = {128, 208, 16};
    constexpr RGB PIPE_MID      = {0, 168, 0};
    constexpr RGB PIPE_DARK     = {0, 96, 0};
    constexpr RGB COIN_YELLOW   = {252, 224, 48};
    constexpr RGB COIN_ORANGE   = {228, 144, 16};
    constexpr RGB MARIO_RED     = {228, 24, 24};
    constexpr RGB MARIO_BLUE    = {24, 68, 216};
    constexpr RGB MARIO_SKIN    = {252, 188, 148};
    constexpr RGB MARIO_HAIR    = {112, 56, 16};
    constexpr RGB FIRE_WHITE    = {252, 252, 240};
    constexpr RGB FIRE_ORANGE   = {248, 88, 24};
    constexpr RGB GOOMBA_BROWN  = {184, 72, 24};
    constexpr RGB GOOMBA_TAN    = {244, 196, 148};
    constexpr RGB KOOPA_GREEN   = {0, 184, 40};
    constexpr RGB KOOPA_YELLOW  = {252, 216, 68};
    constexpr RGB BOWSER_GREEN  = {36, 148, 44};
    constexpr RGB BOWSER_SPIKE  = {248, 248, 232};
    constexpr RGB BOWSER_BELLY  = {244, 184, 84};
    constexpr RGB LAVA_RED      = {236, 40, 16};
    constexpr RGB LAVA_ORANGE   = {252, 152, 32};
    constexpr RGB CASTLE_STONE  = {148, 148, 160};
    constexpr RGB CASTLE_DARK   = {84, 84, 96};
    constexpr RGB BLACK         = {16, 16, 20};
    constexpr RGB WHITE         = {252, 252, 252};
    constexpr RGB TRANSPARENT   = {1, 2, 3};
}

class Canvas {
public:
    int w, h;
    std::vector<RGB> pixels;
    struct TextOverlay {
        int col, row;
        std::string text;
        RGB fg;
        RGB bg;
        bool useBg;
    };
    std::vector<TextOverlay> overlays;

    Canvas(int width, int height) : w(width), h(height), pixels(width * height, Palette::SKY_BLUE) {}

    void clear(RGB c) {
        std::fill(pixels.begin(), pixels.end(), c);
        overlays.clear();
    }

    inline void setPixel(int x, int y, RGB c) {
        if (c == Palette::TRANSPARENT) return;
        if (x >= 0 && x < w && y >= 0 && y < h) {
            pixels[y * w + x] = c;
        }
    }

    void fillRect(int x, int y, int rw, int rh, RGB c) {
        int x0 = std::max(0, x);
        int y0 = std::max(0, y);
        int x1 = std::min(w, x + rw);
        int y1 = std::min(h, y + rh);
        for (int py = y0; py < y1; ++py) {
            for (int px = x0; px < x1; ++px) {
                pixels[py * w + px] = c;
            }
        }
    }

    void drawText(int col, int row, const std::string& txt, RGB fg, RGB bg = Palette::BLACK, bool useBg = false) {
        overlays.push_back({col, row, txt, fg, bg, useBg});
    }

    std::string serialize() const {
        int rows = h / 2;
        std::vector<char> charGrid(rows * w, ' ');
        std::vector<RGB> fgGrid(rows * w, Palette::WHITE);
        std::vector<RGB> bgGrid(rows * w, Palette::BLACK);
        std::vector<bool> isText(rows * w, false);

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < w; ++c) {
                fgGrid[r * w + c] = pixels[(r * 2) * w + c];
                bgGrid[r * w + c] = pixels[(r * 2 + 1) * w + c];
            }
        }

        for (const auto& ov : overlays) {
            if (ov.row < 0 || ov.row >= rows) continue;
            for (size_t i = 0; i < ov.text.size(); ++i) {
                int c = ov.col + static_cast<int>(i);
                if (c < 0 || c >= w) continue;
                int idx = ov.row * w + c;
                isText[idx] = true;
                charGrid[idx] = ov.text[i];
                fgGrid[idx] = ov.fg;
                if (ov.useBg) {
                    bgGrid[idx] = ov.bg;
                } else {
                    bgGrid[idx] = pixels[(ov.row * 2) * w + c];
                }
            }
        }

        std::string out;
        out.reserve(rows * w * 28);
        RGB lastFg = {1, 2, 3};
        RGB lastBg = {1, 2, 3};
        char buf[64];

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < w; ++c) {
                int idx = r * w + c;
                RGB fg = fgGrid[idx];
                RGB bg = bgGrid[idx];

                if (!isText[idx] && fg == bg) {
                    if (bg != lastBg) {
                        int len = std::snprintf(buf, sizeof(buf), "\033[48;2;%d;%d;%dm", bg.r, bg.g, bg.b);
                        out.append(buf, len);
                        lastBg = bg;
                    }
                    out.push_back(' ');
                } else {
                    if (fg != lastFg) {
                        int len = std::snprintf(buf, sizeof(buf), "\033[38;2;%d;%d;%dm", fg.r, fg.g, fg.b);
                        out.append(buf, len);
                        lastFg = fg;
                    }
                    if (bg != lastBg) {
                        int len = std::snprintf(buf, sizeof(buf), "\033[48;2;%d;%d;%dm", bg.r, bg.g, bg.b);
                        out.append(buf, len);
                        lastBg = bg;
                    }
                    if (isText[idx]) {
                        out.push_back(charGrid[idx]);
                    } else {
                        out.append("\xE2\x96\x80");
                    }
                }
            }
            if (r < rows - 1) {
                out.append("\033[0m\r\n");
                lastFg = {1, 2, 3};
                lastBg = {1, 2, 3};
            }
        }
        out.append("\033[0m");
        return out;
    }
};

// ============================================================================
// 3. GAME ENTITIES, PARTICLES & LEVEL STRUCTURES
// ============================================================================
enum class PowerState { SMALL = 0, SUPER = 1, FIRE = 2 };

enum class EnemyType { GOOMBA, KOOPA, KOOPA_SHELL, PIRANHA, BOWSER };

struct Enemy {
    EnemyType type;
    float x, y;
    float vx, vy;
    float baseY;
    int hp = 1;
    bool alive = true;
    bool active = false;
    int animTimer = 0;
    int shellTimer = 0;
    int attackTimer = 0;
};

struct Item {
    enum Kind { MUSHROOM, FIRE_FLOWER, ONE_UP, STAR } kind;
    float x, y;
    float vx, vy;
    float spawnY;
    bool emerging = true;
    bool alive = true;
};

struct Fireball {
    float x, y;
    float vx, vy;
    bool fromBowser = false;
    bool alive = true;
};

struct MovingPlatform {
    float x, y;
    float minY, maxY;
    float vy;
    int width;
};

struct Particle {
    float x, y;
    float vx, vy;
    RGB color;
    int life;
    bool gravity;
};

struct FloatingText {
    float x, y;
    std::string text;
    RGB color;
    int life;
};

struct BlockBump {
    int tx, ty;
    float offsetY;
    float vy;
};

// ============================================================================
// 4. PROCEDURAL PIXEL ART SPRITE RENDERER
// ============================================================================
namespace Sprites {
    void drawMario(Canvas& c, int sx, int sy, PowerState state, bool facingRight, bool crouching, int walkFrame, bool grounded, int invulnTimer) {
        if (invulnTimer > 0 && (invulnTimer / 2) % 2 == 1) return;

        RGB hat = (state == PowerState::FIRE) ? Palette::FIRE_WHITE : Palette::MARIO_RED;
        RGB shirt = Palette::MARIO_RED;
        RGB overalls = (state == PowerState::FIRE) ? Palette::FIRE_WHITE : Palette::MARIO_BLUE;

        auto px = [&](int ox, int oy, RGB col) {
            int drawX = facingRight ? (sx + ox) : (sx + 3 - ox);
            c.setPixel(drawX, sy + oy, col);
        };

        if (state == PowerState::SMALL || crouching) {
            px(1, 0, hat); px(2, 0, hat); px(3, 0, hat);
            px(0, 1, Palette::MARIO_HAIR); px(1, 1, Palette::MARIO_SKIN); px(2, 1, Palette::BLACK); px(3, 1, Palette::MARIO_SKIN);
            px(0, 2, shirt); px(1, 2, overalls); px(2, 2, Palette::COIN_YELLOW); px(3, 2, shirt);
            if (!grounded) {
                px(0, 3, overalls); px(3, 3, Palette::MARIO_HAIR);
            } else if (walkFrame % 2 == 0) {
                px(1, 3, Palette::MARIO_HAIR); px(2, 3, Palette::MARIO_HAIR);
            } else {
                px(0, 3, Palette::MARIO_HAIR); px(3, 3, Palette::MARIO_HAIR);
            }
        } else {
            px(1, 0, hat); px(2, 0, hat);
            px(0, 1, hat); px(1, 1, hat); px(2, 1, hat); px(3, 1, hat);
            px(0, 2, Palette::MARIO_HAIR); px(1, 2, Palette::MARIO_SKIN); px(2, 2, Palette::BLACK); px(3, 2, Palette::MARIO_SKIN);
            px(0, 3, Palette::MARIO_HAIR); px(1, 3, Palette::MARIO_SKIN); px(2, 3, Palette::MARIO_HAIR); px(3, 3, Palette::MARIO_SKIN);
            px(0, 4, shirt); px(1, 4, overalls); px(2, 4, overalls); px(3, 4, shirt);
            px(0, 5, Palette::MARIO_SKIN); px(1, 5, Palette::COIN_YELLOW); px(2, 5, overalls); px(3, 5, Palette::MARIO_SKIN);
            if (!grounded) {
                px(0, 6, Palette::MARIO_HAIR); px(3, 6, Palette::MARIO_HAIR);
            } else if (walkFrame % 2 == 0) {
                px(1, 6, Palette::MARIO_HAIR); px(2, 6, Palette::MARIO_HAIR);
            } else {
                px(0, 6, Palette::MARIO_HAIR); px(3, 6, Palette::MARIO_HAIR);
            }
        }
    }

    void drawGoomba(Canvas& c, int sx, int sy, int frame) {
        c.setPixel(sx + 1, sy + 0, Palette::GOOMBA_BROWN);
        c.setPixel(sx + 2, sy + 0, Palette::GOOMBA_BROWN);
        c.fillRect(sx, sy + 1, 4, 1, Palette::GOOMBA_BROWN);
        c.setPixel(sx + 0, sy + 2, Palette::GOOMBA_BROWN);
        c.setPixel(sx + 1, sy + 2, Palette::WHITE);
        c.setPixel(sx + 2, sy + 2, Palette::WHITE);
        c.setPixel(sx + 3, sy + 2, Palette::GOOMBA_BROWN);
        if (frame % 2 == 0) {
            c.setPixel(sx + 0, sy + 3, Palette::BLACK);
            c.setPixel(sx + 1, sy + 3, Palette::GOOMBA_TAN);
            c.setPixel(sx + 2, sy + 3, Palette::GOOMBA_TAN);
        } else {
            c.setPixel(sx + 1, sy + 3, Palette::GOOMBA_TAN);
            c.setPixel(sx + 2, sy + 3, Palette::GOOMBA_TAN);
            c.setPixel(sx + 3, sy + 3, Palette::BLACK);
        }
    }

    void drawKoopa(Canvas& c, int sx, int sy, bool isShell, bool facingRight, int frame) {
        if (isShell) {
            c.setPixel(sx + 1, sy + 1, Palette::KOOPA_GREEN);
            c.setPixel(sx + 2, sy + 1, Palette::KOOPA_GREEN);
            c.fillRect(sx, sy + 2, 4, 1, Palette::KOOPA_GREEN);
            c.fillRect(sx, sy + 3, 4, 1, Palette::KOOPA_YELLOW);
            return;
        }
        int headX = facingRight ? sx + 3 : sx;
        int shellX = facingRight ? sx : sx + 1;
        c.setPixel(headX, sy + 0, Palette::KOOPA_YELLOW);
        c.setPixel(headX, sy + 1, Palette::KOOPA_YELLOW);
        c.fillRect(shellX, sy + 1, 3, 2, Palette::KOOPA_GREEN);
        c.setPixel(shellX + 1, sy + 2, Palette::WHITE);
        c.setPixel(sx + (frame % 2), sy + 3, Palette::KOOPA_YELLOW);
        c.setPixel(sx + 2 + (frame % 2), sy + 3, Palette::KOOPA_YELLOW);
    }

    void drawPiranha(Canvas& c, int sx, int sy, int frame) {
        RGB lip = (frame % 2 == 0) ? Palette::WHITE : Palette::MARIO_RED;
        c.setPixel(sx + 0, sy + 0, lip);
        c.setPixel(sx + 3, sy + 0, lip);
        c.fillRect(sx, sy + 1, 4, 2, Palette::MARIO_RED);
        c.setPixel(sx + 1, sy + 1, Palette::WHITE);
        c.setPixel(sx + 2, sy + 2, Palette::WHITE);
        c.setPixel(sx + 1, sy + 3, Palette::PIPE_MID);
        c.setPixel(sx + 2, sy + 3, Palette::PIPE_MID);
    }

    void drawBowser(Canvas& c, int sx, int sy, int frame) {
        c.setPixel(sx + 1, sy + 0, Palette::BOWSER_SPIKE);
        c.setPixel(sx + 2, sy + 0, Palette::BOWSER_GREEN);
        c.setPixel(sx + 0, sy + 1, Palette::MARIO_RED);
        c.setPixel(sx + 1, sy + 1, Palette::WHITE);
        c.setPixel(sx + 2, sy + 1, Palette::BOWSER_GREEN);
        c.setPixel(sx + 3, sy + 1, Palette::BOWSER_SPIKE);
        c.fillRect(sx, sy + 2, 3, 2, Palette::BOWSER_BELLY);
        c.setPixel(sx + 0, sy + 3, Palette::WHITE);
        c.fillRect(sx + 3, sy + 2, 4, 4, Palette::BOWSER_GREEN);
        c.setPixel(sx + 7, sy + 2, Palette::BOWSER_SPIKE);
        c.setPixel(sx + 7, sy + 4, Palette::BOWSER_SPIKE);
        c.setPixel(sx + 5, sy + 3, Palette::WHITE);
        c.fillRect(sx + 1, sy + 4, 2, 2, Palette::BOWSER_BELLY);
        c.setPixel(sx + 0, sy + 4, Palette::WHITE);
        int step = (frame % 2);
        c.fillRect(sx + 1 + step, sy + 6, 2, 2, Palette::BOWSER_GREEN);
        c.fillRect(sx + 4 - step, sy + 6, 2, 2, Palette::BOWSER_GREEN);
    }
}

// ============================================================================
// 5. LEVEL DATA & WORLD DEFINITIONS
// ============================================================================
struct LevelDef {
    std::string name;
    int theme;
    int timeLimit;
    std::vector<std::string> map;
    std::vector<Enemy> initialEnemies;
    std::vector<MovingPlatform> initialPlatforms;
};

std::vector<LevelDef> buildCampaign() {
    std::vector<LevelDef> levels;

    LevelDef w11;
    w11.name = "WORLD 1-1";
    w11.theme = 0;
    w11.timeLimit = 400;
    w11.map = {
        "................................................................................................................................................",
        "................................................................................................................................................",
        "...........................................................................................................................................*....",
        "..................................................................BBBBBBBB...BBB?..........................................................|....",
        "...........................................................................................................................................|....",
        "....................?....B?M?B..................................................................B?B........BB....X........XX...............|....",
        "..........................................[]........[]....................................................B..B..XX.......XXX...............|....",
        "....................................[]....{}........{}...................................................B....BXXX......XXXX...............|....",
        "..............................[]....{}....{}........{}..................................................B......XXX.....XXXXX...............|....",
        "...............o.o.o..........{}....{}....{}........{}...........o.o.o.o...........o.o.................B.......XXX....XXXXXX........X......|....",
        "..............................{}....{}....{}........{}................................................B........XXX...XXXXXXX........X......|....",
        "#########################################################################..################..###################################################",
        "#########################################################################..################..###################################################"
    };
    w11.initialEnemies = {
        {EnemyType::GOOMBA, 22 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::GOOMBA, 38 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::PIRANHA, 42.5f * 4.0f, 6 * 4.0f, 0, 0, 6 * 4.0f},
        {EnemyType::GOOMBA, 50 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::GOOMBA, 52 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::KOOPA,  67 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::GOOMBA, 82 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::GOOMBA, 84 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::KOOPA,  98 * 4.0f, 10 * 4.0f, -0.35f, 0, 0},
        {EnemyType::GOOMBA, 114 * 4.0f, 10 * 4.0f, -0.35f, 0, 0}
    };
    levels.push_back(w11);

    LevelDef w12;
    w12.name = "WORLD 1-2";
    w12.theme = 1;
    w12.timeLimit = 400;
    w12.map = {
        "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB........",
        "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB...*....",
        "...........................................................................................................................................|....",
        "....................................BBBBBB........................................BBBB?BBB.................................................|....",
        "...........................................................................................................................................|....",
        "..............?M?.........................................o.o.o...................................................XX.......................|....",
        "....................................o.o.o........................................................[]..............XXX.......................|....",
        "........................XX................................................XX.....................{}.............XXXX.......................|....",
        ".......................XXX..........BBBBBB...............BBBBBB..........XXX.....................{}............XXXXX................X......|....",
        "......................XXXX..............................................XXXX.....................{}...........XXXXXX................X......|....",
        ".....................XXXXX.............................................XXXXX.....................{}..........XXXXXXX................X......|....",
        "##############################...#############.....########################.....################################################################",
        "##############################...#############.....########################.....################################################################"
    };
    w12.initialEnemies = {
        {EnemyType::GOOMBA, 18 * 4.0f, 10 * 4.0f, -0.40f, 0, 0},
        {EnemyType::KOOPA,  36 * 4.0f, 7 * 4.0f,  -0.35f, 0, 0},
        {EnemyType::GOOMBA, 58 * 4.0f, 7 * 4.0f,  -0.40f, 0, 0},
        {EnemyType::PIRANHA, 97.5f * 4.0f, 6 * 4.0f, 0, 0, 6 * 4.0f},
        {EnemyType::KOOPA,  104 * 4.0f, 10 * 4.0f, -0.40f, 0, 0},
        {EnemyType::GOOMBA, 110 * 4.0f, 10 * 4.0f, -0.40f, 0, 0}
    };
    w12.initialPlatforms = {
        {46 * 4.0f, 8 * 4.0f, 4 * 4.0f, 10 * 4.0f, 0.25f, 12}
    };
    levels.push_back(w12);

    LevelDef w14;
    w14.name = "WORLD 1-4";
    w14.theme = 2;
    w14.timeLimit = 300;
    w14.map = {
        "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX",
        "XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX",
        "................................................................................................................................................",
        "................................................................................................................................................",
        "................................................................................................................................................",
        "..................?M?...........................................................................................................................",
        "................................................................................................................................................",
        ".......................................XXXX.......................................................................................A.............",
        "..................................................................................................................................X.............",
        "...................................................XXXX...............................................============================================",
        "..............XXXX....................................................................................X.........................................",
        "XXXXXXXXXXXXXXXXXXXX......XXXXXXXXXX..........XXXXXXXXXX.......XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~",
        "XXXXXXXXXXXXXXXXXXXX~~~~~~XXXXXXXXXX~~~~~~~~~~XXXXXXXXXX~~~~~~~XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~"
    };
    w14.initialEnemies = {
        {EnemyType::GOOMBA, 38 * 4.0f, 6 * 4.0f, -0.35f, 0, 0},
        {EnemyType::KOOPA,  68 * 4.0f, 10 * 4.0f, -0.40f, 0, 0},
        {EnemyType::GOOMBA, 82 * 4.0f, 10 * 4.0f, -0.40f, 0, 0},
        {EnemyType::BOWSER, 128 * 4.0f, 7 * 4.0f, -0.25f, 0, 7 * 4.0f, 5}
    };
    w14.initialPlatforms = {
        {96 * 4.0f, 9 * 4.0f, 5 * 4.0f, 10 * 4.0f, 0.25f, 12}
    };
    levels.push_back(w14);

    return levels;
}

// ============================================================================
// 6. MAIN GAME ENGINE & PHYSICS SIMULATION
// ============================================================================
class SuperMarioGame {
public:
    static constexpr int TILE = 4;

    enum class GameState {
        TITLE,
        STAGE_INTRO,
        PLAYING,
        PAUSED,
        LEVEL_CLEAR,
        GAME_OVER,
        VICTORY
    };

private:
    Terminal term;
    Canvas canvas;
    std::vector<LevelDef> campaign;
    int currentLevelIdx = 0;

    GameState state = GameState::TITLE;
    int stateTimer = 0;
    int globalTick = 0;

    std::vector<std::string> grid;
    int mapW = 0;
    int mapH = 0;
    int theme = 0;

    float px = 12.0f, py = 36.0f;
    float pvx = 0.0f, pvy = 0.0f;
    bool onGround = false;
    bool facingRight = true;
    bool crouching = false;
    PowerState power = PowerState::SMALL;
    int invulnTimer = 0;
    int fireCooldown = 0;
    int jumpHoldFrames = 0;
    int walkAnim = 0;
    float walkDist = 0.0f;
    int stompCombo = 0;

    int score = 0;
    int coins = 0;
    int lives = 3;
    int timeLeft = 400;
    int timeTick = 0;
    float cameraX = 0.0f;

    bool slidingFlag = false;
    float flagY = 0.0f;
    bool bridgeCollapsing = false;
    int bridgeCollapseX = 0;

    std::vector<Enemy> enemies;
    std::vector<Item> items;
    std::vector<Fireball> fireballs;
    std::vector<MovingPlatform> platforms;
    std::vector<Particle> particles;
    std::vector<FloatingText> popups;
    std::vector<BlockBump> bumps;

public:
    SuperMarioGame() : canvas(Terminal::SCREEN_W, Terminal::PIXEL_H) {
        std::srand(static_cast<unsigned int>(std::time(nullptr)));
        campaign = buildCampaign();
    }

    void addScore(int pts, float wx, float wy, bool showPopup = true) {
        score += pts;
        if (showPopup) {
            popups.push_back({wx, wy - 2.0f, std::to_string(pts), Palette::WHITE, 36});
        }
    }

    void addCoin(float wx, float wy) {
        coins++;
        score += 200;
        if (coins >= 100) {
            coins -= 100;
            lives++;
            popups.push_back({wx, wy - 4.0f, "1UP!", Palette::KOOPA_GREEN, 45});
        }
        for (int i = 0; i < 6; ++i) {
            float ang = i * 1.047f;
            particles.push_back({wx + 2.0f, wy + 2.0f, std::cos(ang) * 0.7f, std::sin(ang) * 0.7f - 0.5f, Palette::COIN_YELLOW, 18, true});
        }
    }

    void loadLevel(int idx, bool keepPower = true) {
        currentLevelIdx = idx % static_cast<int>(campaign.size());
        const auto& def = campaign[currentLevelIdx];
        grid = def.map;
        mapH = static_cast<int>(grid.size());
        mapW = static_cast<int>(grid[0].size());
        theme = def.theme;
        timeLeft = def.timeLimit;
        timeTick = 0;

        if (!keepPower) power = PowerState::SMALL;
        px = 12.0f;
        py = 36.0f;
        pvx = 0.0f;
        pvy = 0.0f;
        onGround = false;
        facingRight = true;
        crouching = false;
        invulnTimer = 0;
        stompCombo = 0;
        cameraX = 0.0f;
        slidingFlag = false;
        bridgeCollapsing = false;

        enemies = def.initialEnemies;
        platforms = def.initialPlatforms;
        items.clear();
        fireballs.clear();
        particles.clear();
        popups.clear();
        bumps.clear();
    }

    bool isSolidTile(char t) const {
        return t == '#' || t == 'B' || t == '?' || t == 'M' || t == '1' ||
               t == 'U' || t == 'X' || t == '[' || t == ']' || t == '{' ||
               t == '}' || t == '=';
    }

    char getTile(int tx, int ty) const {
        if (tx < 0 || tx >= mapW) return 'X';
        if (ty < 0) return '.';
        if (ty >= mapH) return '.';
        return grid[ty][tx];
    }

    void setTile(int tx, int ty, char ch) {
        if (tx >= 0 && tx < mapW && ty >= 0 && ty < mapH) {
            grid[ty][tx] = ch;
        }
    }

    int getPlayerHeight() const {
        return (power == PowerState::SMALL || crouching) ? 4 : 7;
    }

    bool overlapsSolid(float x, float y, float w, float h) const {
        int x0 = static_cast<int>(std::floor(x / TILE));
        int x1 = static_cast<int>(std::floor((x + w - 0.01f) / TILE));
        int y0 = static_cast<int>(std::floor(y / TILE));
        int y1 = static_cast<int>(std::floor((y + h - 0.01f) / TILE));
        for (int ty = y0; ty <= y1; ++ty) {
            for (int tx = x0; tx <= x1; ++tx) {
                if (isSolidTile(getTile(tx, ty))) return true;
            }
        }
        return false;
    }

    void triggerBlockHit(int tx, int ty) {
        char t = getTile(tx, ty);
        float wx = tx * static_cast<float>(TILE);
        float wy = ty * static_cast<float>(TILE);

        if (t == '?' || t == 'M' || t == '1') {
            setTile(tx, ty, 'U');
            bumps.push_back({tx, ty, -1.5f, 0.35f});
            if (t == '?') {
                addCoin(wx, wy - 4.0f);
                addScore(200, wx, wy - 4.0f, true);
            } else if (t == 'M') {
                Item::Kind k = (power == PowerState::SMALL) ? Item::MUSHROOM : Item::FIRE_FLOWER;
                items.push_back({k, wx, wy, (k == Item::MUSHROOM ? 0.35f : 0.0f), 0.0f, wy - 4.0f, true, true});
            } else if (t == '1') {
                items.push_back({Item::ONE_UP, wx, wy, 0.35f, 0.0f, wy - 4.0f, true, true});
            }
            for (auto& e : enemies) {
                if (e.alive && std::abs(e.x - wx) < 4.5f && std::abs((e.y + 4.0f) - wy) < 2.5f) {
                    e.alive = false;
                    addScore(100, e.x, e.y);
                }
            }
        } else if (t == 'B') {
            if (power != PowerState::SMALL) {
                setTile(tx, ty, '.');
                addScore(50, wx, wy, false);
                for (int dx = 0; dx < 2; ++dx) {
                    for (int dy = 0; dy < 2; ++dy) {
                        float vx = (dx == 0 ? -0.6f : 0.6f) + ((std::rand() % 10 - 5) * 0.05f);
                        float vy = (dy == 0 ? -1.4f : -0.9f);
                        particles.push_back({wx + dx * 2.0f, wy + dy * 2.0f, vx, vy, Palette::BRICK_RED, 35, true});
                    }
                }
            } else {
                bumps.push_back({tx, ty, -1.5f, 0.35f});
            }
        }
    }

    void damagePlayer() {
        if (invulnTimer > 0) return;
        if (power == PowerState::FIRE) {
            power = PowerState::SUPER;
            invulnTimer = 75;
            popups.push_back({px, py - 2.0f, "SHIELD!", Palette::COIN_YELLOW, 30});
        } else if (power == PowerState::SUPER) {
            power = PowerState::SMALL;
            py += 3.0f;
            invulnTimer = 75;
        } else {
            killPlayer();
        }
    }

    void killPlayer() {
        lives--;
        for (int i = 0; i < 16; ++i) {
            float ang = i * 0.392f;
            particles.push_back({px + 2.0f, py + 2.0f, std::cos(ang) * 1.1f, std::sin(ang) * 1.1f - 0.8f, Palette::MARIO_RED, 40, true});
        }
        if (lives <= 0) {
            state = GameState::GAME_OVER;
            stateTimer = 150;
        } else {
            state = GameState::STAGE_INTRO;
            stateTimer = 90;
            loadLevel(currentLevelIdx, false);
        }
    }

    void updatePlaying(const Terminal::InputState& in) {
        if (in.pause) {
            state = GameState::PAUSED;
            return;
        }
        if (in.restart) {
            loadLevel(currentLevelIdx, false);
            return;
        }

        if (!slidingFlag && !bridgeCollapsing) {
            if (++timeTick >= 24) {
                timeTick = 0;
                if (--timeLeft <= 0) {
                    killPlayer();
                    return;
                }
            }
        }

        if (invulnTimer > 0) --invulnTimer;
        if (fireCooldown > 0) --fireCooldown;

        if (bridgeCollapsing) {
            if (globalTick % 3 == 0) {
                if (bridgeCollapseX > 100) {
                    setTile(bridgeCollapseX, 9, '.');
                    particles.push_back({bridgeCollapseX * 4.0f, 36.0f, 0.0f, 0.5f, Palette::CASTLE_STONE, 20, true});
                    bridgeCollapseX--;
                } else {
                    for (auto& e : enemies) {
                        if (e.type == EnemyType::BOWSER && e.alive) {
                            e.vy += 0.15f;
                            e.y += e.vy;
                            if (e.y > mapH * TILE) {
                                e.alive = false;
                                addScore(5000, e.x, 32.0f);
                                state = GameState::VICTORY;
                                stateTimer = 240;
                            }
                        }
                    }
                }
            }
            updateParticlesAndPopups();
            return;
        }

        if (slidingFlag) {
            py += 0.65f;
            flagY = std::max(flagY, py);
            int groundY = 10 * TILE - getPlayerHeight() + 4;
            if (py >= groundY) {
                py = static_cast<float>(groundY);
                slidingFlag = false;
                state = GameState::LEVEL_CLEAR;
                stateTimer = 110;
                for (int i = 0; i < 25; ++i) {
                    float ang = (std::rand() % 360) * 0.01745f;
                    float spd = 0.4f + (std::rand() % 10) * 0.12f;
                    RGB col = (i % 3 == 0) ? Palette::MARIO_RED : ((i % 3 == 1) ? Palette::COIN_YELLOW : Palette::KOOPA_GREEN);
                    particles.push_back({px + 6.0f, py - 10.0f, std::cos(ang) * spd, std::sin(ang) * spd, col, 45, true});
                }
            }
            updateParticlesAndPopups();
            return;
        }

        bool wantCrouch = in.down && onGround && (power != PowerState::SMALL);
        if (wantCrouch && !crouching) {
            crouching = true;
            py += 3.0f;
        } else if (!wantCrouch && crouching) {
            if (!overlapsSolid(px, py - 3.0f, 3.6f, 7.0f)) {
                crouching = false;
                py -= 3.0f;
            }
        }

        const float ACCEL = onGround ? 0.085f : 0.055f;
        const float FRICTION = onGround ? 0.86f : 0.95f;
        const float MAX_SPEED = 1.25f;

        if (!crouching) {
            if (in.left && !in.right) {
                if (pvx > 0.15f && onGround) pvx -= ACCEL * 2.2f;
                else pvx -= ACCEL;
                facingRight = false;
            } else if (in.right && !in.left) {
                if (pvx < -0.15f && onGround) pvx += ACCEL * 2.2f;
                else pvx += ACCEL;
                facingRight = true;
            } else {
                pvx *= FRICTION;
                if (std::abs(pvx) < 0.03f) pvx = 0.0f;
            }
        } else {
            pvx *= FRICTION;
            if (std::abs(pvx) < 0.03f) pvx = 0.0f;
        }
        pvx = std::max(-MAX_SPEED, std::min(MAX_SPEED, pvx));

        if (in.up && onGround) {
            pvy = -1.75f - std::abs(pvx) * 0.22f;
            onGround = false;
            jumpHoldFrames = 10;
            stompCombo = 0;
        } else if (in.up && jumpHoldFrames > 0 && pvy < 0.0f) {
            pvy -= 0.085f;
            --jumpHoldFrames;
        } else {
            jumpHoldFrames = 0;
        }

        if (in.fire && power == PowerState::FIRE && fireCooldown == 0) {
            int activePlayerFireballs = 0;
            for (const auto& fb : fireballs) if (fb.alive && !fb.fromBowser) activePlayerFireballs++;
            if (activePlayerFireballs < 2) {
                fireballs.push_back({facingRight ? px + 3.5f : px - 1.5f, py + 2.0f, facingRight ? 2.1f : -2.1f, 0.4f, false, true});
                fireCooldown = 14;
            }
        }

        pvy += 0.135f;
        if (pvy > 2.4f) pvy = 2.4f;

        float ph = static_cast<float>(getPlayerHeight());
        float pw = 3.5f;
        px += pvx;
        if (px < cameraX) { px = cameraX; pvx = 0.0f; }
        if (overlapsSolid(px, py, pw, ph)) {
            if (pvx > 0) {
                px = std::floor((px + pw) / TILE) * TILE - pw - 0.01f;
            } else if (pvx < 0) {
                px = std::floor(px / TILE + 1.0f) * TILE + 0.01f;
            }
            pvx = 0.0f;
        }

        onGround = false;
        py += pvy;
        if (overlapsSolid(px, py, pw, ph)) {
            if (pvy > 0) {
                py = std::floor((py + ph) / TILE) * TILE - ph - 0.01f;
                onGround = true;
                stompCombo = 0;
            } else if (pvy < 0) {
                int headTileY = static_cast<int>(std::floor(py / TILE));
                int centerTileX = static_cast<int>(std::floor((px + pw * 0.5f) / TILE));
                triggerBlockHit(centerTileX, headTileY);
                py = (headTileY + 1) * TILE + 0.01f;
                jumpHoldFrames = 0;
            }
            pvy = 0.0f;
        }

        for (auto& plat : platforms) {
            plat.y += plat.vy;
            if (plat.y < plat.minY) { plat.y = plat.minY; plat.vy = std::abs(plat.vy); }
            if (plat.y > plat.maxY) { plat.y = plat.maxY; plat.vy = -std::abs(plat.vy); }

            if (pvy >= 0 && px + pw > plat.x && px < plat.x + plat.width) {
                float feet = py + ph;
                if (feet >= plat.y - 0.5f && feet <= plat.y + 2.2f) {
                    py = plat.y - ph;
                    pvy = 0.0f;
                    onGround = true;
                    stompCombo = 0;
                }
            }
        }

        if (onGround && std::abs(pvx) > 0.08f) {
            walkDist += std::abs(pvx);
            if (walkDist >= 2.2f) {
                walkDist = 0.0f;
                walkAnim++;
            }
        } else {
            walkAnim = 0;
        }

        int tx0 = static_cast<int>(std::floor(px / TILE));
        int tx1 = static_cast<int>(std::floor((px + pw) / TILE));
        int ty0 = static_cast<int>(std::floor(py / TILE));
        int ty1 = static_cast<int>(std::floor((py + ph - 0.1f) / TILE));

        for (int ty = ty0; ty <= ty1; ++ty) {
            for (int tx = tx0; tx <= tx1; ++tx) {
                char t = getTile(tx, ty);
                if (t == 'o') {
                    setTile(tx, ty, '.');
                    addCoin(tx * 4.0f, ty * 4.0f);
                } else if (t == '~') {
                    killPlayer();
                    return;
                } else if ((t == '|' || t == '*') && !slidingFlag) {
                    slidingFlag = true;
                    px = tx * 4.0f - 1.5f;
                    pvx = 0.0f;
                    pvy = 0.0f;
                    flagY = py;
                    int heightBonus = std::max(100, (11 - ty) * 400);
                    addScore(heightBonus, px, py);
                } else if (t == 'A' && !bridgeCollapsing) {
                    setTile(tx, ty, '.');
                    bridgeCollapsing = true;
                    bridgeCollapseX = tx - 1;
                    pvx = 0.0f;
                    pvy = 0.0f;
                }
            }
        }

        if (py > mapH * TILE + 2) {
            killPlayer();
            return;
        }

        float targetCam = px - Terminal::SCREEN_W * 0.36f;
        if (targetCam > cameraX) {
            cameraX = targetCam;
        }
        float maxCam = static_cast<float>(mapW * TILE - Terminal::SCREEN_W);
        if (cameraX > maxCam) cameraX = maxCam;

        for (auto& it : items) {
            if (!it.alive) continue;
            if (it.emerging) {
                it.y -= 0.25f;
                if (it.y <= it.spawnY) {
                    it.y = it.spawnY;
                    it.emerging = false;
                }
            } else {
                if (it.kind == Item::MUSHROOM || it.kind == Item::ONE_UP) {
                    it.vy += 0.12f;
                    if (it.vy > 2.0f) it.vy = 2.0f;
                    it.x += it.vx;
                    if (overlapsSolid(it.x, it.y, 3.8f, 3.8f)) {
                        it.x -= it.vx;
                        it.vx = -it.vx;
                    }
                    it.y += it.vy;
                    if (overlapsSolid(it.x, it.y, 3.8f, 3.8f)) {
                        it.y = std::floor((it.y + 3.8f) / TILE) * TILE - 3.8f - 0.01f;
                        it.vy = 0.0f;
                    }
                }
            }
            if (px < it.x + 3.8f && px + pw > it.x && py < it.y + 3.8f && py + ph > it.y) {
                it.alive = false;
                if (it.kind == Item::MUSHROOM) {
                    if (power == PowerState::SMALL) {
                        power = PowerState::SUPER;
                        py -= 3.0f;
                    }
                    addScore(1000, it.x, it.y);
                } else if (it.kind == Item::FIRE_FLOWER) {
                    if (power == PowerState::SMALL) py -= 3.0f;
                    power = PowerState::FIRE;
                    addScore(1000, it.x, it.y);
                } else if (it.kind == Item::ONE_UP) {
                    lives++;
                    popups.push_back({it.x, it.y - 2.0f, "1UP!", Palette::KOOPA_GREEN, 45});
                }
            }
        }

        for (auto& fb : fireballs) {
            if (!fb.alive) continue;
            fb.x += fb.vx;
            if (!fb.fromBowser) {
                fb.vy += 0.16f;
                fb.y += fb.vy;
                if (overlapsSolid(fb.x, fb.y, 1.8f, 1.8f)) {
                    if (overlapsSolid(fb.x, fb.y - fb.vy, 1.8f, 1.8f)) {
                        fb.alive = false;
                        particles.push_back({fb.x, fb.y, 0, 0, Palette::FIRE_ORANGE, 10, false});
                    } else {
                        fb.y -= fb.vy;
                        fb.vy = -1.1f;
                    }
                }
                for (auto& e : enemies) {
                    if (!e.alive) continue;
                    float ew = (e.type == EnemyType::BOWSER) ? 8.0f : 4.0f;
                    float eh = (e.type == EnemyType::BOWSER) ? 8.0f : 4.0f;
                    if (fb.x < e.x + ew && fb.x + 2.0f > e.x && fb.y < e.y + eh && fb.y + 2.0f > e.y) {
                        fb.alive = false;
                        particles.push_back({fb.x, fb.y, 0, 0, Palette::FIRE_ORANGE, 12, false});
                        if (e.type == EnemyType::BOWSER) {
                            e.hp--;
                            if (e.hp <= 0) {
                                e.alive = false;
                                addScore(5000, e.x, e.y);
                            }
                        } else {
                            e.alive = false;
                            addScore(200, e.x, e.y);
                        }
                        break;
                    }
                }
            } else {
                if (px < fb.x + 3.0f && px + pw > fb.x && py < fb.y + 2.0f && py + ph > fb.y) {
                    fb.alive = false;
                    damagePlayer();
                }
            }
            if (fb.x < cameraX - 8 || fb.x > cameraX + Terminal::SCREEN_W + 16 || fb.y > mapH * TILE) {
                fb.alive = false;
            }
        }

        for (size_t i = 0; i < enemies.size(); ++i) {
            auto& e = enemies[i];
            if (!e.alive) continue;

            if (!e.active) {
                if (e.x < cameraX + Terminal::SCREEN_W + 12.0f) e.active = true;
                else continue;
            }

            e.animTimer++;

            if (e.type == EnemyType::PIRANHA) {
                float cycle = std::sin(e.animTimer * 0.045f);
                bool marioNearPipe = std::abs((px + 2.0f) - (e.x + 2.0f)) < 6.0f;
                if (cycle > 0.0f && !marioNearPipe) {
                    e.y = e.baseY - cycle * 4.0f;
                } else {
                    e.y = e.baseY + 1.5f;
                }
                if (e.y < e.baseY - 0.5f) {
                    if (px < e.x + 3.5f && px + pw > e.x + 0.5f && py < e.y + 3.8f && py + ph > e.y) {
                        damagePlayer();
                    }
                }
                continue;
            }

            if (e.type == EnemyType::BOWSER) {
                e.x += e.vx;
                if (e.x < 118 * 4.0f) { e.x = 118 * 4.0f; e.vx = std::abs(e.vx); }
                if (e.x > 132 * 4.0f) { e.x = 132 * 4.0f; e.vx = -std::abs(e.vx); }
                e.vy += 0.10f;
                e.y += e.vy;
                if (e.y >= 7 * 4.0f) {
                    e.y = 7 * 4.0f;
                    e.vy = (e.animTimer % 95 == 0) ? -1.45f : 0.0f;
                }
                if (++e.attackTimer >= 85) {
                    e.attackTimer = 0;
                    fireballs.push_back({e.x - 2.0f, e.y + 2.0f, -1.35f, 0.0f, true, true});
                }
                if (px < e.x + 7.5f && px + pw > e.x && py < e.y + 7.5f && py + ph > e.y) {
                    damagePlayer();
                }
                continue;
            }

            e.vy += 0.13f;
            if (e.vy > 2.2f) e.vy = 2.2f;

            e.x += e.vx;
            if (overlapsSolid(e.x, e.y, 3.8f, 3.8f)) {
                e.x -= e.vx;
                e.vx = -e.vx;
            }
            e.y += e.vy;
            if (overlapsSolid(e.x, e.y, 3.8f, 3.8f)) {
                e.y = std::floor((e.y + 3.8f) / TILE) * TILE - 3.8f - 0.01f;
                e.vy = 0.0f;
            }
            if (e.y > mapH * TILE) {
                e.alive = false;
                continue;
            }

            if (e.type == EnemyType::KOOPA_SHELL && std::abs(e.vx) > 0.5f) {
                for (size_t j = 0; j < enemies.size(); ++j) {
                    if (i == j || !enemies[j].alive) continue;
                    auto& other = enemies[j];
                    if (other.type == EnemyType::BOWSER || other.type == EnemyType::PIRANHA) continue;
                    if (e.x < other.x + 3.8f && e.x + 3.8f > other.x && e.y < other.y + 3.8f && e.y + 3.8f > other.y) {
                        other.alive = false;
                        addScore(400, other.x, other.y);
                    }
                }
            }

            if (px < e.x + 3.6f && px + pw > e.x + 0.2f && py < e.y + 3.8f && py + ph > e.y) {
                bool stomped = (pvy > 0.0f) && ((py + ph - pvy) <= e.y + 2.2f);
                if (stomped) {
                    pvy = -1.45f;
                    onGround = false;
                    int pts = 100 * (1 << std::min(stompCombo++, 4));
                    addScore(pts, e.x, e.y);

                    if (e.type == EnemyType::GOOMBA) {
                        e.alive = false;
                        for (int k = 0; k < 5; ++k) {
                            particles.push_back({e.x + 2.0f, e.y + 3.0f, (k - 2) * 0.3f, -0.5f, Palette::GOOMBA_BROWN, 15, true});
                        }
                    } else if (e.type == EnemyType::KOOPA) {
                        e.type = EnemyType::KOOPA_SHELL;
                        e.vx = 0.0f;
                    } else if (e.type == EnemyType::KOOPA_SHELL) {
                        if (std::abs(e.vx) > 0.1f) {
                            e.vx = 0.0f;
                        } else {
                            e.vx = (px + pw * 0.5f < e.x + 2.0f) ? 2.1f : -2.1f;
                        }
                    }
                } else {
                    if (e.type == EnemyType::KOOPA_SHELL && std::abs(e.vx) < 0.1f) {
                        e.vx = (px + pw * 0.5f < e.x + 2.0f) ? 2.1f : -2.1f;
                        addScore(400, e.x, e.y);
                    } else {
                        damagePlayer();
                    }
                }
            }
        }

        for (auto& b : bumps) {
            b.offsetY += b.vy;
            b.vy += 0.18f;
            if (b.offsetY >= 0.0f) b.offsetY = 0.0f;
        }
        bumps.erase(std::remove_if(bumps.begin(), bumps.end(), [](const BlockBump& b) { return b.offsetY == 0.0f; }), bumps.end());

        updateParticlesAndPopups();
    }

    void updateParticlesAndPopups() {
        for (auto& p : particles) {
            p.x += p.vx;
            p.y += p.vy;
            if (p.gravity) p.vy += 0.08f;
            p.life--;
        }
        particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0; }), particles.end());

        for (auto& pop : popups) {
            pop.y -= 0.18f;
            pop.life--;
        }
        popups.erase(std::remove_if(popups.begin(), popups.end(), [](const FloatingText& f) { return f.life <= 0; }), popups.end());
    }

    // ========================================================================
    // 7. SCENE RENDERER
    // ========================================================================
    void renderBackgroundParallax() {
        RGB bg = (theme == 0) ? Palette::SKY_BLUE : (theme == 1 ? Palette::UNDERGROUND : Palette::CASTLE_BG);
        canvas.clear(bg);

        if (theme == 0) {
            int hillScroll = static_cast<int>(cameraX * 0.25f);
            for (int i = -1; i < 6; ++i) {
                int hx = i * 48 - (hillScroll % 48);
                canvas.fillRect(hx + 4, 38, 12, 6, Palette::HILL_GREEN);
                canvas.fillRect(hx + 6, 35, 8, 3, Palette::HILL_GREEN);
                canvas.fillRect(hx + 8, 33, 4, 2, Palette::HILL_GREEN);
                canvas.setPixel(hx + 8, 37, Palette::HILL_DARK);
                canvas.setPixel(hx + 11, 39, Palette::HILL_DARK);
            }
            int cloudScroll = static_cast<int>(cameraX * 0.4f);
            for (int i = -1; i < 7; ++i) {
                int cx = i * 38 - (cloudScroll % 38) + 6;
                int cy = (i % 2 == 0) ? 8 : 13;
                canvas.fillRect(cx + 2, cy, 8, 2, Palette::CLOUD_WHITE);
                canvas.fillRect(cx, cy + 2, 12, 2, Palette::CLOUD_WHITE);
                canvas.fillRect(cx + 1, cy + 4, 10, 1, Palette::CLOUD_SHADE);
            }
            int bushScroll = static_cast<int>(cameraX);
            for (int i = 0; i < 14; ++i) {
                int bx = i * 44 + 14 - bushScroll;
                if (bx > -16 && bx < Terminal::SCREEN_W + 4) {
                    canvas.fillRect(bx, 42, 10, 2, Palette::BUSH_GREEN);
                    canvas.fillRect(bx + 2, 40, 6, 2, Palette::BUSH_GREEN);
                }
            }
        } else if (theme == 2) {
            int scroll = static_cast<int>(cameraX * 0.5f);
            for (int i = 0; i < 12; ++i) {
                int wx = i * 32 + 10 - scroll;
                if (wx > -8 && wx < Terminal::SCREEN_W + 8) {
                    canvas.fillRect(wx, 14, 4, 8, Palette::CASTLE_DARK);
                    canvas.fillRect(wx + 1, 15, 2, 6, Palette::LAVA_ORANGE);
                }
            }
        }
    }

    void renderWorld() {
        renderBackgroundParallax();

        int camX = static_cast<int>(std::round(cameraX));
        int startTileX = std::max(0, camX / TILE - 1);
        int endTileX = std::min(mapW - 1, (camX + Terminal::SCREEN_W) / TILE + 2);

        for (int ty = 0; ty < mapH; ++ty) {
            for (int tx = startTileX; tx <= endTileX; ++tx) {
                char t = grid[ty][tx];
                if (t == '.') continue;

                int sx = tx * TILE - camX;
                int sy = ty * TILE;

                for (const auto& b : bumps) {
                    if (b.tx == tx && b.ty == ty) {
                        sy += static_cast<int>(std::round(b.offsetY));
                    }
                }

                switch (t) {
                    case '#': {
                        RGB top = (theme == 1) ? Palette::GROUND_UG : Palette::GROUND_TOP;
                        RGB body = (theme == 1) ? Palette::GROUND_UG_DK : Palette::GROUND_DARK;
                        canvas.fillRect(sx, sy, 4, 1, top);
                        canvas.fillRect(sx, sy + 1, 4, 3, body);
                        canvas.setPixel(sx + 1, sy + 2, top);
                        canvas.setPixel(sx + 3, sy + 3, top);
                        break;
                    }
                    case 'B': {
                        canvas.fillRect(sx, sy, 4, 4, Palette::BRICK_RED);
                        canvas.fillRect(sx, sy + 1, 4, 1, Palette::BRICK_LINE);
                        canvas.fillRect(sx, sy + 3, 4, 1, Palette::BRICK_LINE);
                        canvas.setPixel(sx + 1, sy + 0, Palette::BRICK_LINE);
                        canvas.setPixel(sx + 3, sy + 2, Palette::BRICK_LINE);
                        break;
                    }
                    case '?':
                    case 'M':
                    case '1': {
                        bool pulse = ((globalTick / 10) % 2 == 0);
                        RGB gold = pulse ? Palette::QUESTION_GOLD : Palette::COIN_YELLOW;
                        canvas.fillRect(sx, sy, 4, 4, gold);
                        canvas.setPixel(sx + 0, sy + 0, Palette::QUESTION_DARK);
                        canvas.setPixel(sx + 3, sy + 0, Palette::QUESTION_DARK);
                        canvas.setPixel(sx + 0, sy + 3, Palette::QUESTION_DARK);
                        canvas.setPixel(sx + 3, sy + 3, Palette::QUESTION_DARK);
                        canvas.setPixel(sx + 1, sy + 1, Palette::WHITE);
                        canvas.setPixel(sx + 2, sy + 2, Palette::QUESTION_DARK);
                        break;
                    }
                    case 'U': {
                        canvas.fillRect(sx, sy, 4, 4, Palette::USED_BROWN);
                        canvas.setPixel(sx + 0, sy + 0, Palette::BLACK);
                        canvas.setPixel(sx + 3, sy + 0, Palette::BLACK);
                        canvas.setPixel(sx + 0, sy + 3, Palette::BLACK);
                        canvas.setPixel(sx + 3, sy + 3, Palette::BLACK);
                        break;
                    }
                    case 'X': {
                        RGB stone = (theme == 2) ? Palette::CASTLE_STONE : Palette::GROUND_TOP;
                        RGB dark  = (theme == 2) ? Palette::CASTLE_DARK  : Palette::GROUND_DARK;
                        canvas.fillRect(sx, sy, 4, 4, stone);
                        canvas.fillRect(sx + 1, sy + 1, 2, 2, dark);
                        break;
                    }
                    case '[': {
                        canvas.fillRect(sx, sy, 4, 4, Palette::PIPE_MID);
                        canvas.fillRect(sx + 1, sy, 1, 4, Palette::PIPE_LIGHT);
                        canvas.fillRect(sx, sy, 4, 1, Palette::PIPE_LIGHT);
                        break;
                    }
                    case ']': {
                        canvas.fillRect(sx, sy, 4, 4, Palette::PIPE_MID);
                        canvas.fillRect(sx + 3, sy, 1, 4, Palette::PIPE_DARK);
                        canvas.fillRect(sx, sy, 4, 1, Palette::PIPE_LIGHT);
                        break;
                    }
                    case '{': {
                        canvas.fillRect(sx + 1, sy, 3, 4, Palette::PIPE_MID);
                        canvas.fillRect(sx + 1, sy, 1, 4, Palette::PIPE_LIGHT);
                        break;
                    }
                    case '}': {
                        canvas.fillRect(sx, sy, 3, 4, Palette::PIPE_MID);
                        canvas.fillRect(sx + 2, sy, 1, 4, Palette::PIPE_DARK);
                        break;
                    }
                    case 'o': {
                        int shimmer = (globalTick / 8) % 2;
                        canvas.fillRect(sx + 1, sy, 2, 4, shimmer ? Palette::COIN_YELLOW : Palette::COIN_ORANGE);
                        canvas.setPixel(sx + 1, sy + 1, Palette::WHITE);
                        break;
                    }
                    case '~': {
                        int wave = ((globalTick / 6 + tx) % 2);
                        canvas.fillRect(sx, sy + wave, 4, 4 - wave, Palette::LAVA_RED);
                        canvas.fillRect(sx, sy + wave, 4, 1, Palette::LAVA_ORANGE);
                        break;
                    }
                    case '=': {
                        canvas.fillRect(sx, sy, 4, 2, Palette::MARIO_RED);
                        canvas.fillRect(sx, sy + 2, 4, 1, Palette::COIN_YELLOW);
                        break;
                    }
                    case 'A': {
                        canvas.fillRect(sx + 1, sy, 2, 4, Palette::COIN_YELLOW);
                        canvas.fillRect(sx, sy, 2, 2, Palette::WHITE);
                        break;
                    }
                    case '|': {
                        canvas.fillRect(sx + 1, sy, 2, 4, Palette::WHITE);
                        break;
                    }
                    case '*': {
                        canvas.fillRect(sx + 1, sy + 1, 2, 2, Palette::KOOPA_GREEN);
                        int fy = slidingFlag ? static_cast<int>(flagY) : sy + 3;
                        canvas.fillRect(sx - 3, fy, 4, 3, Palette::MARIO_RED);
                        break;
                    }
                    default: break;
                }
            }
        }

        if (theme != 2) {
            int castleX = 142 * TILE - camX;
            if (castleX < Terminal::SCREEN_W + 10) {
                canvas.fillRect(castleX, 32, 12, 12, Palette::BRICK_RED);
                canvas.fillRect(castleX + 2, 27, 8, 5, Palette::BRICK_RED);
                canvas.fillRect(castleX + 4, 37, 4, 7, Palette::BLACK);
            }
        }

        for (const auto& plat : platforms) {
            int sx = static_cast<int>(std::round(plat.x)) - camX;
            int sy = static_cast<int>(std::round(plat.y));
            canvas.fillRect(sx, sy, plat.width, 2, Palette::COIN_YELLOW);
            canvas.fillRect(sx, sy + 2, plat.width, 1, Palette::MARIO_RED);
        }

        for (const auto& it : items) {
            if (!it.alive) continue;
            int sx = static_cast<int>(std::round(it.x)) - camX;
            int sy = static_cast<int>(std::round(it.y));
            if (it.kind == Item::MUSHROOM || it.kind == Item::ONE_UP) {
                RGB cap = (it.kind == Item::MUSHROOM) ? Palette::MARIO_RED : Palette::KOOPA_GREEN;
                canvas.fillRect(sx + 1, sy, 2, 1, cap);
                canvas.fillRect(sx, sy + 1, 4, 2, cap);
                canvas.setPixel(sx + 1, sy + 1, Palette::WHITE);
                canvas.setPixel(sx + 2, sy + 2, Palette::WHITE);
                canvas.fillRect(sx + 1, sy + 3, 2, 1, Palette::MARIO_SKIN);
            } else {
                RGB petal = ((globalTick / 4) % 2 == 0) ? Palette::FIRE_ORANGE : Palette::COIN_YELLOW;
                canvas.fillRect(sx, sy, 4, 2, petal);
                canvas.fillRect(sx + 1, sy, 2, 2, Palette::WHITE);
                canvas.fillRect(sx + 1, sy + 2, 2, 2, Palette::KOOPA_GREEN);
            }
        }

        for (const auto& e : enemies) {
            if (!e.alive || !e.active) continue;
            int sx = static_cast<int>(std::round(e.x)) - camX;
            int sy = static_cast<int>(std::round(e.y));
            int frame = (e.animTimer / 8);
            switch (e.type) {
                case EnemyType::GOOMBA:
                    Sprites::drawGoomba(canvas, sx, sy, frame);
                    break;
                case EnemyType::KOOPA:
                    Sprites::drawKoopa(canvas, sx, sy, false, e.vx > 0, frame);
                    break;
                case EnemyType::KOOPA_SHELL:
                    Sprites::drawKoopa(canvas, sx, sy, true, e.vx > 0, frame);
                    break;
                case EnemyType::PIRANHA:
                    if (e.y < e.baseY - 0.5f) {
                        Sprites::drawPiranha(canvas, sx, sy, frame);
                    }
                    break;
                case EnemyType::BOWSER:
                    Sprites::drawBowser(canvas, sx, sy, frame);
                    break;
            }
        }

        for (const auto& fb : fireballs) {
            if (!fb.alive) continue;
            int sx = static_cast<int>(std::round(fb.x)) - camX;
            int sy = static_cast<int>(std::round(fb.y));
            canvas.fillRect(sx, sy, 2, 2, Palette::FIRE_ORANGE);
            canvas.setPixel(sx + ((globalTick / 2) % 2), sy, Palette::COIN_YELLOW);
        }

        Sprites::drawMario(canvas,
                           static_cast<int>(std::round(px)) - camX,
                           static_cast<int>(std::round(py)),
                           power, facingRight, crouching, walkAnim, onGround, invulnTimer);

        for (const auto& p : particles) {
            int sx = static_cast<int>(std::round(p.x)) - camX;
            int sy = static_cast<int>(std::round(p.y));
            canvas.setPixel(sx, sy, p.color);
        }

        for (const auto& pop : popups) {
            int col = static_cast<int>(std::round(pop.x)) - camX;
            int row = static_cast<int>(std::round(pop.y)) / 2;
            canvas.drawText(col, row, pop.text, pop.color);
        }

        renderHUD();
    }

    void renderHUD() {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "MARIO %06d    COINS x%02d    %-9s    TIME %03d    LIVES x%d",
                      score, coins, campaign[currentLevelIdx].name.c_str(), timeLeft, lives);
        canvas.drawText(4, 0, buf, Palette::WHITE);
    }

    void renderTitleScreen() {
        canvas.clear(Palette::SKY_BLUE);
        canvas.fillRect(0, 44, Terminal::SCREEN_W, 2, Palette::GROUND_TOP);
        canvas.fillRect(0, 46, Terminal::SCREEN_W, 6, Palette::GROUND_DARK);
        canvas.fillRect(10, 36, 16, 8, Palette::HILL_GREEN);
        canvas.fillRect(14, 32, 8, 4, Palette::HILL_GREEN);

        canvas.fillRect(18, 8, 60, 14, Palette::MARIO_RED);
        canvas.fillRect(19, 9, 58, 12, Palette::BRICK_RED);
        canvas.drawText(31, 5, "SUPER MARIO BROS. C++", Palette::COIN_YELLOW, Palette::BRICK_RED, true);
        canvas.drawText(27, 7, "ROUND 2 CHAMPIONSHIP EDITION", Palette::WHITE, Palette::BRICK_RED, true);
        canvas.drawText(26, 9, "ZERO DEPENDENCIES - PURE C++17", Palette::MARIO_SKIN, Palette::BRICK_RED, true);

        Sprites::drawMario(canvas, 28, 40, PowerState::FIRE, true, false, (globalTick / 6), true, 0);
        Sprites::drawGoomba(canvas, 46, 40, (globalTick / 8));
        Sprites::drawKoopa(canvas, 56, 40, false, false, (globalTick / 8));
        Sprites::drawBowser(canvas, 70, 36, (globalTick / 10));

        if ((globalTick / 15) % 2 == 0) {
            canvas.drawText(33, 14, ">>> PRESS ANY KEY TO START <<<", Palette::WHITE);
        }
        canvas.drawText(16, 17, "MOVE: A/D or ARROWS   JUMP: W/SPACE   FIRE: F/ENTER   QUIT: Q", Palette::BLACK);
    }

    void renderStageIntro() {
        canvas.clear(Palette::BLACK);
        char titleBuf[64];
        std::snprintf(titleBuf, sizeof(titleBuf), "%s", campaign[currentLevelIdx].name.c_str());
        canvas.drawText(43, 9, titleBuf, Palette::WHITE, Palette::BLACK, true);
        Sprites::drawMario(canvas, 42, 24, power, true, false, 0, true, 0);
        char lifeBuf[32];
        std::snprintf(lifeBuf, sizeof(lifeBuf), "x  %d", lives);
        canvas.drawText(49, 12, lifeBuf, Palette::WHITE, Palette::BLACK, true);
    }

    void renderEndScreen(bool victory) {
        canvas.clear(Palette::BLACK);
        if (victory) {
            canvas.drawText(34, 8, "CONGRATULATIONS! BOWSER DEFEATED!", Palette::COIN_YELLOW, Palette::BLACK, true);
            canvas.drawText(35, 10, "YOU SAVED THE MUSHROOM KINGDOM!", Palette::WHITE, Palette::BLACK, true);
            Sprites::drawMario(canvas, 46, 26, PowerState::FIRE, true, false, (globalTick / 6), true, 0);
        } else {
            canvas.drawText(43, 10, "GAME OVER", Palette::MARIO_RED, Palette::BLACK, true);
        }
        char scoreBuf[64];
        std::snprintf(scoreBuf, sizeof(scoreBuf), "FINAL SCORE: %06d", score);
        canvas.drawText(38, 16, scoreBuf, Palette::WHITE, Palette::BLACK, true);
        canvas.drawText(33, 19, "PRESS ANY KEY TO PLAY AGAIN", Palette::KOOPA_GREEN, Palette::BLACK, true);
    }

    void run() {
        using clock = std::chrono::steady_clock;
        constexpr auto frameDuration = std::chrono::milliseconds(16);

        while (true) {
            auto frameStart = clock::now();
            globalTick++;

            Terminal::InputState in = term.pollInput();
            if (in.quit) break;

            switch (state) {
                case GameState::TITLE:
                    renderTitleScreen();
                    if (in.anyKey) {
                        score = 0;
                        coins = 0;
                        lives = 3;
                        loadLevel(0, false);
                        state = GameState::STAGE_INTRO;
                        stateTimer = 85;
                    }
                    break;

                case GameState::STAGE_INTRO:
                    renderStageIntro();
                    if (--stateTimer <= 0) {
                        state = GameState::PLAYING;
                    }
                    break;

                case GameState::PLAYING:
                    updatePlaying(in);
                    renderWorld();
                    break;

                case GameState::PAUSED:
                    renderWorld();
                    canvas.drawText(41, 12, "=== PAUSED ===", Palette::COIN_YELLOW, Palette::BLACK, true);
                    if (in.pause) {
                        state = GameState::PLAYING;
                    }
                    break;

                case GameState::LEVEL_CLEAR:
                    updateParticlesAndPopups();
                    renderWorld();
                    canvas.drawText(36, 10, "COURSE CLEAR!", Palette::COIN_YELLOW, Palette::BLACK, true);
                    if (timeLeft > 0) {
                        int drain = std::min(timeLeft, 5);
                        timeLeft -= drain;
                        score += drain * 50;
                    } else if (--stateTimer <= 0) {
                        if (currentLevelIdx + 1 < static_cast<int>(campaign.size())) {
                            loadLevel(currentLevelIdx + 1, true);
                            state = GameState::STAGE_INTRO;
                            stateTimer = 85;
                        } else {
                            state = GameState::VICTORY;
                            stateTimer = 240;
                        }
                    }
                    break;

                case GameState::GAME_OVER:
                case GameState::VICTORY:
                    renderEndScreen(state == GameState::VICTORY);
                    if (--stateTimer <= 0 && in.anyKey) {
                        state = GameState::TITLE;
                    }
                    break;
            }

            term.present(canvas.serialize());

            auto elapsed = clock::now() - frameStart;
            if (elapsed < frameDuration) {
                std::this_thread::sleep_for(frameDuration - elapsed);
            }
        }
    }
};

int main() {
    SuperMarioGame game;
    game.run();
    return 0;
}
