// ============================================================================
//  SUPER TERMINAL BROS  -  a Mario-style platformer in ONE C++17 file.
//  No external libraries, no external links: only the C++ standard library
//  plus the operating system's own terminal API (termios on Linux/macOS,
//  conio/windows.h on Windows). Graphics are drawn in the terminal with
//  256-colour half-block pixels (every character cell = 2 pixels).
//
//  Build :  g++ -O2 -std=c++17 mario-claude.cpp -o mario
//  Run   :  ./mario        (terminal at least 80 columns x 24 rows)
//           ./mario --demo (headless auto-play smoke test)
//
//  Controls: A/D or Left/Right = run   W/Up/Space = jump   S/Down = brake
//            Enter = start / restart   Q = quit
//  Goal: stomp Goombas, hit ? blocks, grab the mushroom, reach the flagpole.
// ============================================================================
#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
  #include <conio.h>
  #include <windows.h>
#else
  #include <sys/ioctl.h>
  #include <termios.h>
  #include <unistd.h>
#endif

constexpr int W = 80, H = 48, T = 8, ROWS = 6, LEN = 200;   // screen px, tile px
enum Key { K_UP = 1001, K_DOWN, K_RIGHT, K_LEFT };
static volatile std::sig_atomic_t quitFlag = 0;

// ---------------------------------------------------------------- terminal --
#ifndef _WIN32
static termios oldTio;
#endif
static void restoreTerm() {
    std::fputs("\x1b[0m\x1b[?25h\x1b[?1049l", stdout);
    std::fflush(stdout);
#ifndef _WIN32
    tcsetattr(0, TCSANOW, &oldTio);
#endif
}
static bool setupTerm() {
    int cols = 80, rows = 24;
#ifdef _WIN32
    HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE); DWORD mode = 0;
    GetConsoleMode(o, &mode); SetConsoleMode(o, mode | 0x0004);   // enable ANSI
    SetConsoleOutputCP(65001);
    CONSOLE_SCREEN_BUFFER_INFO ci;
    if (GetConsoleScreenBufferInfo(o, &ci)) { cols = ci.srWindow.Right - ci.srWindow.Left + 1; rows = ci.srWindow.Bottom - ci.srWindow.Top + 1; }
#else
    winsize ws;
    if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col) { cols = ws.ws_col; rows = ws.ws_row; }
    tcgetattr(0, &oldTio);
    termios t = oldTio; t.c_lflag &= ~(ICANON | ECHO); t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
    tcsetattr(0, TCSANOW, &t);
#endif
    if (cols < W || rows < H / 2) {
        std::printf("Please enlarge the terminal to at least %dx%d (now %dx%d) and run again.\n", W, H / 2, cols, rows);
#ifndef _WIN32
        tcsetattr(0, TCSANOW, &oldTio);
#endif
        return false;
    }
    std::fputs("\x1b[?1049h\x1b[?25l\x1b[2J", stdout);
    std::atexit(restoreTerm);
    std::signal(SIGINT, [](int) { quitFlag = 1; });
    return true;
}
static std::vector<int> pollKeys() {
    std::vector<int> k;
#ifdef _WIN32
    while (_kbhit()) {
        int c = _getch();
        if (c == 0 || c == 224) { int d = _getch(); if (d == 72) k.push_back(K_UP); else if (d == 80) k.push_back(K_DOWN); else if (d == 77) k.push_back(K_RIGHT); else if (d == 75) k.push_back(K_LEFT); }
        else k.push_back(c);
    }
#else
    unsigned char b[64]; ssize_t n = read(0, b, sizeof b);
    for (ssize_t i = 0; i < n; i++) {
        if (b[i] == 27 && i + 2 < n && b[i + 1] == '[') {
            char d = (char)b[i + 2];
            if (d == 'A') k.push_back(K_UP); else if (d == 'B') k.push_back(K_DOWN); else if (d == 'C') k.push_back(K_RIGHT); else if (d == 'D') k.push_back(K_LEFT);
            i += 2;
        } else k.push_back(b[i]);
    }
#endif
    return k;
}

// ------------------------------------------------------------------- world --
struct Body { float x = 0, y = 0, vx = 0, vy = 0, w = 8, h = 8; bool ground = false, hitX = false; int hx = -1, hy = -1; };
static Body mk(float x, float y, float vx, float w, float h) { Body b; b.x = x; b.y = y; b.vx = vx; b.w = w; b.h = h; return b; }
struct Goomba { Body b; int squash = 0; bool alive = true; };
struct Shroom { Body b; bool alive = true; };
struct Pop { float x, y, vy; int life; };

static std::vector<std::string> M;
static std::vector<std::pair<int, int>> mushBlocks;
static std::vector<Goomba> gms; static std::vector<Shroom> mus; static std::vector<Pop> pops;
static Body m; static bool big = false;
static int inv = 0, face = 1, anim = 0, leftT = 0, rightT = 0, jumpBuf = 0, tick = 0, stT = 0;
static int score = 0, coins = 0, lives = 3, timeLeft = 300;
static float cam = 0;
enum State { TITLE, PLAY, DYING, WIN, OVER } state = TITLE;

static bool solid(int tx, int ty) {
    if (tx < 0 || tx >= LEN) return true;
    if (ty < 0 || ty >= ROWS) return false;
    return std::strchr("GB?USPQpq", M[ty][tx]) != nullptr;
}
static bool hitSolid(float x, float y, float w, float h, int &ox, int &oy) {
    int x0 = (int)std::floor(x / T), x1 = (int)std::floor((x + w - 0.01f) / T);
    int y0 = (int)std::floor(y / T), y1 = (int)std::floor((y + h - 0.01f) / T);
    bool f = false; float best = 1e9f, cx = x + w / 2;
    for (int ty = y0; ty <= y1; ty++) for (int tx = x0; tx <= x1; tx++)
        if (solid(tx, ty)) { float d = std::fabs(tx * T + T / 2 - cx); if (d < best) { best = d; ox = tx; oy = ty; f = true; } }
    return f;
}
static void step(Body &b) {          // axis-separated tile collision
    int tx = 0, ty = 0; b.hitX = false; b.hx = b.hy = -1; b.ground = false;
    b.x += b.vx;
    if (hitSolid(b.x, b.y, b.w, b.h, tx, ty)) { b.x = b.vx > 0 ? tx * T - b.w : (tx + 1) * T; b.hitX = true; }
    b.y += b.vy;
    if (hitSolid(b.x, b.y, b.w, b.h, tx, ty)) {
        if (b.vy > 0) { b.y = ty * T - b.h; b.ground = true; } else { b.y = (ty + 1) * T; b.hx = tx; b.hy = ty; }
        b.vy = 0;
    }
}
static void build() {
    M.assign(ROWS, std::string(LEN, ' '));
    const int gaps[][2] = {{40, 42}, {83, 86}, {121, 123}, {150, 153}};
    for (int x = 0; x < LEN; x++) {
        bool gap = false; for (auto &g : gaps) if (x >= g[0] && x <= g[1]) gap = true;
        if (!gap) M[4][x] = M[5][x] = 'G';
    }
    auto put = [&](int x, int y, char c) { M[y][x] = c; };
    auto pipe = [&](int x, int h) { for (int k = 0; k < h; k++) { int y = 4 - h + k; put(x, y, k ? 'p' : 'P'); put(x + 1, y, k ? 'q' : 'Q'); } };
    pipe(30, 2); pipe(52, 1); pipe(96, 2); pipe(138, 2);
    put(14, 1, '?');
    for (int k = 0; k < 5; k++) put(20 + k, 1, k % 2 ? '?' : 'B');
    put(58, 1, 'B'); put(59, 1, '?'); put(60, 1, 'B');
    put(100, 1, '?'); for (int k = 101; k <= 103; k++) put(k, 1, 'B'); put(104, 1, '?');
    put(124, 1, 'B'); put(125, 1, '?'); put(126, 1, 'B');
    mushBlocks = {{14, 1}, {21, 1}, {125, 1}};
    for (int x : {41, 84, 85, 122, 151, 152}) put(x, 2, 'c');
    for (int x = 66; x <= 70; x++) put(x, 2, 'c');
    for (int base : {166, 176}) for (int k = 0; k < 3; k++) for (int h = 0; h <= k; h++) put(base + k, 3 - h, 'S');
    for (int y = 0; y <= 3; y++) put(190, y, 'F');
    gms.clear(); mus.clear(); pops.clear();
    for (int x : {18, 25, 34, 47, 57, 64, 72, 90, 100, 108, 128, 133, 146, 160, 172, 183}) { Goomba g; g.b = mk(x * T, 24, -0.3f, 8, 8); gms.push_back(g); }
}
static void reset(bool full) {
    if (full) { score = 0; coins = 0; lives = 3; }
    build(); m = mk(3 * T, 24, 0, 6, 8); big = false; inv = 0; face = 1; cam = 0;
    leftT = rightT = jumpBuf = 0; timeLeft = 300; tick = 0; stT = 0;
}
static void die() { state = DYING; stT = 0; m.vy = -3.2f; m.vx = 0; lives--; }
static void hurt() { if (big) { big = false; m.h = 8; m.y += 4; inv = 90; } else die(); }
static void bump(int tx, int ty) {
    char &c = M[ty][tx];
    if (c == '?') {
        c = 'U'; bool mush = false;
        for (auto &p : mushBlocks) if (p.first == tx && p.second == ty) mush = true;
        if (mush) { Shroom s; s.b = mk(tx * T, (ty - 1) * T, 0.5f, 8, 8); mus.push_back(s); }
        else { coins++; score += 200; pops.push_back({tx * T + 2.f, ty * T - 4.f, -2.5f, 22}); }
    } else if (c == 'B' && big) { c = ' '; score += 50; }
    for (auto &g : gms)   // anything standing on the bumped block gets knocked out
        if (g.alive && !g.squash && std::fabs(g.b.y + g.b.h - ty * T) < 2 && g.b.x + g.b.w > tx * T && g.b.x < (tx + 1) * T) { g.squash = 25; score += 100; }
}
static bool overlap(const Body &a, const Body &b) { return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y; }

static void handleKey(int c) {
    if (c >= 'A' && c <= 'Z') c += 32;
    if (c == 'q') quitFlag = 1;
    if (state == PLAY) {
        if (c == 'a' || c == K_LEFT) { leftT = 27; rightT = 0; }
        else if (c == 'd' || c == K_RIGHT) { rightT = 27; leftT = 0; }
        else if (c == 'w' || c == ' ' || c == K_UP) jumpBuf = 8;
        else if (c == 's' || c == K_DOWN) { leftT = rightT = 0; m.vx *= 0.3f; }
    } else if (c == '\r' || c == '\n' || (c == ' ' && state == TITLE)) {
        if (state == TITLE || state == OVER || state == WIN) { reset(true); state = PLAY; }
    }
}

static void update() {
    tick++;
    if (state == PLAY) {
        if (tick % 60 == 0 && --timeLeft <= 0) die();
        int dir = rightT > 0 ? 1 : leftT > 0 ? -1 : 0;
        if (rightT > 0) rightT--;
        if (leftT > 0) leftT--;
        if (dir) { if (dir * m.vx < 0) m.vx += dir * 0.12f; m.vx = std::clamp(m.vx + dir * 0.06f, -1.05f, 1.05f); }
        else { m.vx *= 0.88f; if (std::fabs(m.vx) < 0.05f) m.vx = 0; }
        if (m.vx) face = m.vx > 0 ? 1 : -1;
        if (jumpBuf > 0) { jumpBuf--; if (m.ground) { m.vy = -3.4f - 0.25f * std::fabs(m.vx); jumpBuf = 0; } }
        m.vy = std::min(m.vy + 0.22f, 4.f);
        step(m);
        if (m.hitX) m.vx = 0;
        if (m.x < cam) { m.x = cam; if (m.vx < 0) m.vx = 0; }
        if (m.hx >= 0) bump(m.hx, m.hy);
        if (m.y > ROWS * T + 4) die();
        if (inv > 0) inv--;
        if (m.ground && std::fabs(m.vx) > 0.1f) anim += (int)(std::fabs(m.vx) * 3 + 1);
        int x0 = (int)std::floor(m.x / T), x1 = (int)std::floor((m.x + m.w - 0.01f) / T), y0 = (int)std::floor(m.y / T), y1 = (int)std::floor((m.y + m.h - 0.01f) / T);
        for (int ty = std::max(y0, 0); ty <= std::min(y1, ROWS - 1); ty++) for (int tx = x0; tx <= x1; tx++) {
            if (tx < 0 || tx >= LEN) continue;
            if (M[ty][tx] == 'c') { M[ty][tx] = ' '; coins++; score += 200; if (coins % 100 == 0) lives++; }
            if (M[ty][tx] == 'F' && state == PLAY) { state = WIN; stT = 0; score += 1000; m.vx = 0; }
        }
        for (auto &g : gms) {
            if (!g.alive) continue;
            if (g.squash) { if (--g.squash == 0) g.alive = false; continue; }
            if (g.b.x > cam + W + 24 || g.b.x < cam - 40) continue;
            g.b.vy = std::min(g.b.vy + 0.22f, 4.f); step(g.b);
            if (g.b.hitX) g.b.vx = -g.b.vx;
            if (g.b.y > ROWS * T + 16) { g.alive = false; continue; }
            if (state == PLAY && overlap(m, g.b)) {
                if (m.vy > 0.3f && m.y + m.h - g.b.y < 6.5f) { g.squash = 30; m.vy = -2.4f; score += 100; }
                else if (inv == 0) hurt();
            }
        }
        for (auto &s : mus) {
            if (!s.alive) continue;
            s.b.vy = std::min(s.b.vy + 0.22f, 4.f); step(s.b);
            if (s.b.hitX) s.b.vx = -s.b.vx;
            if (s.b.y > ROWS * T + 16) s.alive = false;
            if (s.alive && overlap(m, s.b)) { s.alive = false; score += 1000; if (!big) { big = true; m.h = 12; m.y -= 4; } }
        }
        cam = std::max(cam, std::clamp(m.x - 32, 0.f, (float)(LEN * T - W)));
    } else if (state == DYING) {
        stT++; m.vy += 0.22f; m.y += m.vy;
        if (stT > 110) { if (lives > 0) { reset(false); state = PLAY; } else state = OVER; }
    } else if (state == WIN) {
        stT++; if (timeLeft > 0) { timeLeft--; score += 50; }
    }
    for (auto &p : pops) { p.y += p.vy; p.vy += 0.15f; p.life--; }
    pops.erase(std::remove_if(pops.begin(), pops.end(), [](const Pop &p) { return p.life <= 0; }), pops.end());
}

// ---------------------------------------------------------------- graphics --
static int px[H][W]; static char ov[H / 2][W];
static void P(int x, int y, int c) { if (c >= 0 && x >= 0 && x < W && y >= 0 && y < H) px[y][x] = c; }
static int col(char c) {
    switch (c) { case 'r': return 196; case 's': return 223; case 'b': return 94; case 'u': return 27; case 'k': return 16;
                 case 'w': return 231; case 'y': return 220; case 'o': return 130; case 'e': return 250; default: return -1; }
}
static void spr(const std::vector<std::string> &rows, int sx, int sy, bool flip) {
    for (size_t j = 0; j < rows.size(); j++) for (size_t i = 0; i < rows[j].size(); i++)
        P(sx + (flip ? (int)(rows[j].size() - 1 - i) : (int)i), sy + (int)j, col(rows[j][i]));
}
static const std::vector<std::string> HEAD = {"..rrrr..", ".rrrrrrr", "..bssbs.", ".bsssss."};
static const std::vector<std::string> BODYS = {"..ruur..", ".ruuuur."};
static const std::vector<std::string> BODYB = {"..ruur..", "rruuuurr", "ssuuuuss", ".ruuuur."};
static const std::vector<std::string> LEGS[4] = {
    {".uu..uu.", ".uu..uu.", "..u..u..", "..b..b.."}, {"uu...uu.", ".u..uu..", ".u...u..", "bb...bb."},
    {".uu.uu..", "..uuu...", "..u.u...", "..bbb..."}, {"uu...uu.", "u.....u.", "b.....b.", "........"}};
static const std::vector<std::string> GOOMBA[2] = {{"..oooo..", ".oooooo.", "oooooooo", "owkookwo", "oooooooo", ".osssso.", "..ssss..", ".kk..kk."},
                                                   {"..oooo..", ".oooooo.", "oooooooo", "owkookwo", "oooooooo", ".osssso.", "..ssss..", "kk....kk"}};
static const std::vector<std::string> SQUASH = {"oooooooo", "okkookko", ".kkkkkk."};
static const std::vector<std::string> SHROOM = {"..rrrr..", ".rwwrrr.", "rrwwrrwr", "rrrrrwwr", "..ssss..", ".sksskss", ".ssssss.", "..ssss.."};
static const std::vector<std::string> QB = {"oooooooo", "oyyyyyyo", "oyybbyyo", "oyyybyyo", "oyybyyyo", "oyyyyyyo", "oyybyyyo", "oooooooo"};
static const std::vector<std::string> CLOUD = {".....www.....", "..wwwwwwwww..", ".wwwwwwwwwww.", "wwwwwwwwwwwww"};

static int tilePix(char c, int i, int j, int ty) {
    switch (c) {
        case 'G': if (ty == 4 && j < 2) return j == 0 ? 120 : 34; return (j == 3 || j == 7 || i == (j < 3 ? 5 : 1)) ? 94 : 130;
        case 'B': return (j == 3 || j == 7 || i == (j < 3 ? 3 : 7)) ? 94 : 166;
        case '?': return col(QB[j][i]);
        case 'U': return (i == 0 || j == 0 || i == 7 || j == 7) ? 130 : 94;
        case 'S': return (i == 7 || j == 7) ? 94 : (i == 0 || j == 0) ? 223 : 137;
        case 'P': case 'p': { if ((c == 'P') && (j == 0 || j == 7)) return 22; return i == 0 ? 22 : i < 3 ? 120 : 34; }
        case 'Q': case 'q': { if ((c == 'Q') && (j == 0 || j == 7)) return 22; return i == 7 ? 22 : i >= 5 ? 28 : 34; }
        case 'F': if (i == 3 || i == 4) return 231; return (ty == 0 && i < 3 && j <= 5 - i * 2 + 2) ? 34 : -1;
        case 'c': return (i >= 2 && i <= 5 && j >= 1 && j <= 6) ? ((i == 3 || i == 4) && j >= 2 && j <= 5 ? 226 : 220) : -1;
    }
    return -1;
}
static void text(int row, int c0, const std::string &s) { for (size_t i = 0; i < s.size() && c0 + (int)i < W; i++) if (c0 + (int)i >= 0) ov[row][c0 + i] = s[i]; }
static void center(int row, const std::string &s) { text(row, (W - (int)s.size()) / 2, s); }

static void render() {
    int cx = (int)cam;
    for (auto &r : px) for (int &v : r) v = 117;
    for (int k = 0; k < 8; k++) {
        int x = ((k * 53 + 10 - (int)(cam * 0.5f)) % 424 + 424) % 424 - 20;
        spr(CLOUD, x, 3 + (k * 7) % 11, false);
    }
    for (int tx = cx / T; tx <= std::min(LEN - 1, (cx + W) / T); tx++) for (int ty = 0; ty < ROWS; ty++) {
        char c = M[ty][tx]; if (c == ' ') continue;
        for (int j = 0; j < T; j++) for (int i = 0; i < T; i++) P(tx * T + i - cx, ty * T + j, tilePix(c, i, j, ty));
    }
    for (auto &s : mus) if (s.alive) spr(SHROOM, (int)s.b.x - cx, (int)s.b.y, false);
    for (auto &g : gms) if (g.alive) {
        if (g.squash) spr(SQUASH, (int)g.b.x - cx, (int)g.b.y + 5, false);
        else spr(GOOMBA[(tick / 12) % 2], (int)g.b.x - cx, (int)g.b.y, false);
    }
    for (auto &p : pops) spr({"y", "y"}, (int)p.x - cx + 2, (int)p.y, false), P((int)p.x - cx + 3, (int)p.y, 220), P((int)p.x - cx + 3, (int)p.y + 1, 220);
    if (!(inv > 0 && (inv / 4) % 2) || state != PLAY) {
        int f = state == DYING || !m.ground ? 3 : std::fabs(m.vx) > 0.1f ? 1 + (anim / 6) % 2 : 0;
        std::vector<std::string> s = HEAD;
        const auto &body = big ? BODYB : BODYS; s.insert(s.end(), body.begin(), body.end());
        const auto &lg = LEGS[f]; s.insert(s.end(), lg.begin() + (big ? 0 : 2), lg.end());
        spr(s, (int)m.x - 1 - cx, (int)m.y, face < 0);
    }
    std::memset(ov, 0, sizeof ov);
    char hud[96];
    std::snprintf(hud, sizeof hud, " SCORE %06d   COINS x%02d   WORLD 1-1   TIME %03d   LIVES %d", score, coins, timeLeft, lives);
    for (int c = 0; c < W; c++) ov[0][c] = ' ';
    text(0, 0, hud);
    if (state == TITLE) {
        for (int r = 4; r <= 15; r++) for (int c = 14; c < 66; c++) ov[r][c] = ' ';
        center(5, "S U P E R   T E R M I N A L   B R O S"); center(7, "Stomp Goombas. Smash blocks. Reach the flag.");
        center(9, "A / D or arrows  run      W / Space / Up  jump"); center(10, "S / Down  brake              Q  quit");
        center(13, "Press ENTER to start");
    } else if (state == WIN) {
        for (int r = 6; r <= 13; r++) for (int c = 22; c < 58; c++) ov[r][c] = ' ';
        char b[64]; std::snprintf(b, sizeof b, "FINAL SCORE  %06d", score);
        center(7, "C O U R S E   C L E A R !"); center(9, b); if (stT > 90 && timeLeft == 0) center(12, "Press ENTER to play again");
    } else if (state == OVER) {
        for (int r = 8; r <= 13; r++) for (int c = 26; c < 54; c++) ov[r][c] = ' ';
        center(9, "G A M E   O V E R"); center(12, "Press ENTER to try again");
    }
    std::string out = "\x1b[H"; int lf = -1, lb = -1; char t[32];
    for (int r = 0; r < H / 2; r++) {
        for (int c = 0; c < W; c++) {
            int f = px[2 * r][c], b = px[2 * r + 1][c]; const char *g = "\xE2\x96\x80";   // upper half block
            char one[2] = {0, 0};
            if (ov[r][c]) { f = 231; b = 16; one[0] = ov[r][c]; g = one; }
            if (f != lf) { std::snprintf(t, sizeof t, "\x1b[38;5;%dm", f); out += t; lf = f; }
            if (b != lb) { std::snprintf(t, sizeof t, "\x1b[48;5;%dm", b); out += t; lb = b; }
            out += g;
        }
        if (r < H / 2 - 1) { out += "\x1b[0m\n"; lf = lb = -1; }
    }
    std::fwrite(out.data(), 1, out.size(), stdout); std::fflush(stdout);
}

int main(int argc, char **argv) {
    bool demo = argc > 1 && !std::strcmp(argv[1], "--demo");
    reset(true);
    if (demo) {   // headless smoke test: auto-run right and jump, then draw one frame
        state = PLAY;
        for (int i = 0; i < 6000 && state != OVER && state != WIN; i++) {
            handleKey('d');
            int ahead = (int)((m.x + 14) / T); bool jump = !solid(ahead, 3) ? M[4][std::min(ahead, LEN - 1)] == ' ' : true;
            for (auto &g : gms) if (g.alive && !g.squash && g.b.x - m.x > 0 && g.b.x - m.x < 26 && std::fabs(g.b.y - m.y) < 12) jump = true;
            if (jump && m.ground) handleKey(' ');
            update();
        }
        std::fprintf(stderr, "demo: state=%d x=%.0f score=%d coins=%d lives=%d\n", (int)state, m.x, score, coins, lives);
        render(); std::puts("");
        return 0;
    }
    if (!setupTerm()) return 1;
    using clk = std::chrono::steady_clock;
    auto next = clk::now(); const auto dt = std::chrono::microseconds(16667);
    for (long frame = 0; !quitFlag; frame++) {
        for (int k : pollKeys()) handleKey(k);
        update();
        if (frame % 2 == 0) render();
        next += dt; std::this_thread::sleep_until(next);
    }
    return 0;
}
