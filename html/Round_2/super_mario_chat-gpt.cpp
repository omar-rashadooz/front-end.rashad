#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <cctype>
#include <limits>

// MARIO QUEST - A single-file, standard-library-only C++ platform game.
// Build: g++ -std=c++17 -O2 -Wall -Wextra -pedantic Mario_Quest.cpp -o mario_quest
// Controls: A/D = move, W = jump, S = wait, Q = quit.

namespace {
constexpr int MAP_W = 72;
constexpr int MAP_H = 19;

struct Point { int x = 0, y = 0; };
struct Enemy { int x, y, left, right, direction; bool alive = true; };

struct Level {
    std::vector<std::string> tiles;
    std::vector<Point> coins;
    std::vector<Enemy> enemies;
    Point start{2, 15};
    int goalX = 68;
};

class Game {
public:
    Game() { loadLevel(0); }

    void run() {
        title();
        while (!quit_ && !won_) {
            render();
            std::cout << "\n[ A ] Left   [ D ] Right   [ W ] Jump   [ S ] Wait   [ Q ] Quit\n";
            std::cout << "Your move: " << std::flush;
            char command = 0;
            if (!(std::cin >> command)) break;
            command = static_cast<char>(std::tolower(static_cast<unsigned char>(command)));
            if (command == 'q') { quit_ = true; break; }
            if (command == 'a') moveHorizontal(-1);
            else if (command == 'd') moveHorizontal(1);
            else if (command == 'w') jump();
            else if (command != 's') continue;
            updateWorld();
            if (player_.x >= level_.goalX) advanceLevel();
        }
        if (won_) {
            std::cout << "\n***************************************\n"
                      << "       YOU ARE THE SUPER STAR!         \n"
                      << "***************************************\n"
                      << "Final score: " << score_ << "\n";
        } else if (quit_) {
            std::cout << "\nThanks for playing! Final score: " << score_ << "\n";
        }
    }

private:
    Level level_;
    Point player_{2, 15};
    int velocityY_ = 0;
    int score_ = 0;
    int lives_ = 3;
    int levelNumber_ = 0;
    bool grounded_ = false;
    bool quit_ = false;
    bool won_ = false;
    int invulnerability_ = 0;

    void title() const {
        std::cout << "\n==============================================\n"
                  << "                 MARIO QUEST                 \n"
                  << "       A tiny platform adventure in C++       \n"
                  << "==============================================\n"
                  << "Collect coins, jump on Goombas, and reach the flag.\n"
                  << "Three stages. Three lives. One big adventure.\n"
                  << "Press Enter to begin..." << std::flush;
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cin.get();
    }

    void loadLevel(int index) {
        levelNumber_ = index;
        level_ = Level{};
        level_.tiles.assign(MAP_H, std::string(MAP_W, ' '));
        for (int x = 0; x < MAP_W; ++x) {
            level_.tiles[MAP_H - 1][x] = '=';
            level_.tiles[MAP_H - 2][x] = '=';
        }
        // Decorative, solid platforms. The layouts change from stage to stage.
        if (index == 0) {
            platform(10, 13, 7); platform(22, 11, 8); platform(37, 13, 8);
            platform(51, 10, 9); platform(62, 13, 5);
            addCoins({{5,14},{12,12},{14,12},{25,10},{28,10},{40,12},{43,12},{54,9},{57,9},{64,12}});
            level_.enemies = {{17,15,15,21,1,true},{33,15,30,36,-1,true},{47,15,44,50,1,true},{60,15,58,64,-1,true}};
        } else if (index == 1) {
            platform(7, 12, 8); platform(19, 9, 8); platform(32, 12, 9);
            platform(47, 9, 8); platform(60, 12, 7);
            addCoins({{9,11},{12,11},{21,8},{24,8},{27,8},{35,11},{39,11},{49,8},{52,8},{63,11},{66,11}});
            level_.enemies = {{14,15,11,18,1,true},{29,15,26,32,-1,true},{43,15,40,46,1,true},{57,15,54,60,-1,true},{67,15,65,70,1,true}};
        } else {
            platform(8, 13, 7); platform(18, 10, 8); platform(31, 13, 8);
            platform(43, 10, 8); platform(56, 13, 9); platform(66, 9, 4);
            addCoins({{10,12},{13,12},{20,9},{23,9},{26,9},{33,12},{36,12},{45,9},{48,9},{58,12},{61,12},{68,8}});
            level_.enemies = {{13,15,10,17,1,true},{28,15,25,31,-1,true},{40,15,37,43,1,true},{53,15,50,56,-1,true},{64,15,61,69,1,true}};
        }
        // A small staircase near the finish makes the flag feel like a destination.
        for (int i = 0; i < 4; ++i) platform(65 + i, 15 - i, 1);
        level_.start = {2, 15};
        level_.goalX = 69;
        player_ = level_.start;
        velocityY_ = 0;
        grounded_ = true;
        invulnerability_ = 0;
    }

    void platform(int x, int y, int length) {
        for (int i = 0; i < length && x + i < MAP_W; ++i)
            if (y >= 0 && y < MAP_H) level_.tiles[y][x + i] = '#';
    }

    void addCoins(const std::vector<Point>& coins) {
        level_.coins.insert(level_.coins.end(), coins.begin(), coins.end());
    }

    bool solid(int x, int y) const {
        if (x < 0 || x >= MAP_W || y >= MAP_H) return true;
        if (y < 0) return false;
        return level_.tiles[y][x] == '#' || level_.tiles[y][x] == '=';
    }

    bool onGround() const { return solid(player_.x, player_.y + 1); }

    void moveHorizontal(int direction) {
        const int nextX = player_.x + direction;
        if (!solid(nextX, player_.y) && !solid(nextX, player_.y - 1)) player_.x = nextX;
    }

    void jump() {
        if (onGround() || grounded_) {
            velocityY_ = -4;
            grounded_ = false;
        }
    }

    void updateWorld() {
        // Gravity and vertical collision are processed one tile at a time.
        if (velocityY_ < 4) ++velocityY_;
        int steps = std::abs(velocityY_);
        const int direction = velocityY_ < 0 ? -1 : 1;
        for (int i = 0; i < steps; ++i) {
            if (!solid(player_.x, player_.y + direction)) player_.y += direction;
            else {
                if (direction > 0) grounded_ = true;
                velocityY_ = 0;
                break;
            }
        }
        if (!onGround()) grounded_ = false;
        else if (velocityY_ >= 0) grounded_ = true;

        collectCoins();
        updateEnemies();
        if (invulnerability_ > 0) --invulnerability_;
        checkEnemyCollisions();
        if (player_.y >= MAP_H - 2) { // Safety net: respawn if the player somehow falls out.
            loseLife();
        }
    }

    void collectCoins() {
        auto it = level_.coins.begin();
        while (it != level_.coins.end()) {
            if (it->x == player_.x && it->y == player_.y) {
                score_ += 100;
                it = level_.coins.erase(it);
            } else ++it;
        }
    }

    void updateEnemies() {
        for (auto& enemy : level_.enemies) {
            if (!enemy.alive) continue;
            int next = enemy.x + enemy.direction;
            if (next < enemy.left || next > enemy.right) {
                enemy.direction *= -1;
                next = enemy.x + enemy.direction;
            }
            if (next >= enemy.left && next <= enemy.right && !solid(next, enemy.y)) enemy.x = next;
        }
    }

    void checkEnemyCollisions() {
        if (invulnerability_ > 0) return;
        for (auto& enemy : level_.enemies) {
            if (!enemy.alive || enemy.x != player_.x) continue;
            if (player_.y == enemy.y && velocityY_ < 0) continue;
            if (player_.y == enemy.y && velocityY_ > 0) {
                enemy.alive = false;
                score_ += 250;
                velocityY_ = -2;
                grounded_ = false;
                std::cout << "\nBoing! Enemy defeated! +250 points\n";
            } else if (player_.y == enemy.y) {
                loseLife();
                return;
            }
        }
    }

    void loseLife() {
        --lives_;
        if (lives_ <= 0) {
            render();
            std::cout << "\nGAME OVER! Final score: " << score_ << "\n";
            quit_ = true;
            return;
        }
        std::cout << "\nOuch! A life was lost. Lives remaining: " << lives_ << "\n";
        player_ = level_.start;
        velocityY_ = 0;
        grounded_ = true;
        invulnerability_ = 3;
    }

    void advanceLevel() {
        score_ += 200;
        if (level_.coins.empty()) score_ += 300;
        if (levelNumber_ == 2) { won_ = true; return; }
        std::cout << "\nSTAGE CLEAR! +200 bonus. Get ready for the next world!\n";
        loadLevel(levelNumber_ + 1);
    }

    void render() const {
        // A clean, portable terminal refresh (no OS-specific console library).
        std::cout << std::string(35, '\n');
        std::cout << "MARIO QUEST  |  WORLD " << (levelNumber_ + 1) << "-1"
                  << "  |  SCORE: " << score_ << "  |  LIVES: " << lives_
                  << "  |  COINS LEFT: " << level_.coins.size() << "\n\n";
        for (int y = 0; y < MAP_H; ++y) {
            for (int x = 0; x < MAP_W; ++x) {
                char ch = level_.tiles[y][x];
                if (x == level_.goalX && y == 8) ch = 'F';
                for (const auto& coin : level_.coins)
                    if (coin.x == x && coin.y == y) { ch = 'o'; break; }
                for (const auto& enemy : level_.enemies)
                    if (enemy.alive && enemy.x == x && enemy.y == y) { ch = 'M'; break; }
                if (player_.x == x && player_.y == y) ch = '@';
                std::cout << ch;
            }
            std::cout << '\n';
        }
        std::cout << "\nLegend: @ You   M Goomba   o Coin   # Platform   F Flag\n";
    }
};
} // namespace

int main() {
    Game game;
    game.run();
    return 0;
}
