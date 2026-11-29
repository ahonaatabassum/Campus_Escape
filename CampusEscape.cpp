// Campus Escape - OpenGL/GLUT game
// Compile: g++ CampusEscape.cpp -o CampusEscape -lglut -lGLU -lGL
// Keys: Arrow/WASD move, ENTER start/next, P pause, R restart, ESC exit
#include <GL/glut.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <queue>
using namespace std;

#define PI 3.14159265f

const int ROWS = 21, COLS = 21;
const int TILE = 28;
const int HUD  = 60;
const int WIN_W = COLS * TILE;
const int WIN_H = ROWS * TILE + HUD;

// map: # wall, . book, o coffee, D portal door
const char* LEVEL[ROWS] = {
"#####################",
"#....#.........#....#",
"#o##.#.###.###.#.##o#",
"#.##.#.###.###.#.##.#",
"#...................#",
"#.##.#.#.###.#.#.##.#",
"#....#.#.....#.#....#",
"####.###.###.###.####",
"####.#.........#.####",
"####.#.###.###.#.####",
"D......#.....#......D",
"####.#.###.###.#.####",
"####.#.........#.####",
"####.#.###.###.#.####",
"#....#.........#....#",
"#.##.###.###.###.##.#",
"#o.#.....#.#.....#.o#",
"##.#.#.#.#.#.#.#.#.##",
"#....#.#.....#.#....#",
"#.######.###.######.#",
"#####################"
};

enum { S_MENU, S_PLAY, S_DEAD, S_CLEAR, S_OVER, S_WIN };

int  state = S_MENU;
int  level = 1, score = 0, lives = 3;
int  booksLeft = 0;
int  tick = 0;
int  coffeeTimer = 0;
int  deadTimer = 0;
bool paused = false;
const int COFFEE_TIME = 420;

char grid[ROWS][COLS];

const int dr[4] = { -1, 0, 1, 0 };
const int dc[4] = { 0, 1, 0, -1 };

struct Actor {
    int r, c;
    int pr, pc;
    float t;
    int dir;
};

struct Guard {
    Actor a;
    int type;
    int sr, sc;
    int delay;
    bool fright;
    float cr, cg, cb;
};

Actor player;
int   wantDir = -1;
Guard guards[4];

const int PLAYER_R = 18, PLAYER_C = 10;

bool inside(int r, int c) { return r >= 0 && r < ROWS && c >= 0 && c < COLS; }

bool playerOpen(int r, int c) { return inside(r, c) && grid[r][c] != '#'; }

bool guardOpen(int r, int c)
{
    return inside(r, c) && grid[r][c] != '#' && grid[r][c] != 'D';
}

float cellX(float c) { return c * TILE + TILE / 2.0f; }
float cellY(float r) { return (ROWS - 1 - r) * TILE + TILE / 2.0f; }

float actorCol(const Actor& a) { return a.pc + (a.c - a.pc) * a.t; }
float actorRow(const Actor& a) { return a.pr + (a.r - a.pr) * a.t; }

int manhattan(int r1, int c1, int r2, int c2) { return abs(r1 - r2) + abs(c1 - c2); }

// BFS: shortest path, returns the first direction to walk
int bfsDir(int sr, int sc, int tr, int tc, int rev)
{
    if (sr == tr && sc == tc) return -1;

    bool vis[ROWS][COLS];
    int  first[ROWS][COLS];
    memset(vis, 0, sizeof(vis));

    queue< pair<int, int> > q;
    vis[sr][sc] = true;

    for (int d = 0; d < 4; d++) {
        if (d == rev) continue;
        int nr = sr + dr[d], nc = sc + dc[d];
        if (guardOpen(nr, nc) && !vis[nr][nc]) {
            vis[nr][nc] = true;
            first[nr][nc] = d;
            q.push(make_pair(nr, nc));
        }
    }

    while (!q.empty()) {
        pair<int, int> cur = q.front();
        q.pop();
        if (cur.first == tr && cur.second == tc) return first[tr][tc];
        for (int d = 0; d < 4; d++) {
            int nr = cur.first + dr[d], nc = cur.second + dc[d];
            if (guardOpen(nr, nc) && !vis[nr][nc]) {
                vis[nr][nc] = true;
                first[nr][nc] = first[cur.first][cur.second];
                q.push(make_pair(nr, nc));
            }
        }
    }
    return -1;
}

void resetActors()
{
    player.r = player.pr = PLAYER_R;
    player.c = player.pc = PLAYER_C;
    player.t = 1; player.dir = -1;
    wantDir = -1;

    for (int i = 0; i < 4; i++) {
        Guard& g = guards[i];
        g.a.r = g.a.pr = g.sr;
        g.a.c = g.a.pc = g.sc;
        g.a.t = 1; g.a.dir = -1;
        g.fright = false;
        g.delay = 30 + i * 100;
    }
}

void loadLevel()
{
    booksLeft = 0;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            grid[r][c] = LEVEL[r][c];
            if (grid[r][c] == '.') booksLeft++;
        }

    int homes[4][2] = { {10, 8}, {10, 10}, {10, 12}, {8, 10} };
    float col[4][3] = { {0.9f, 0.1f, 0.1f}, {1.0f, 0.4f, 0.7f},
                        {0.1f, 0.8f, 0.9f}, {1.0f, 0.6f, 0.1f} };
    for (int i = 0; i < 4; i++) {
        guards[i].type = i;
        guards[i].sr = homes[i][0];
        guards[i].sc = homes[i][1];
        guards[i].cr = col[i][0]; guards[i].cg = col[i][1]; guards[i].cb = col[i][2];
        if (grid[homes[i][0]][homes[i][1]] == '.') {
            grid[homes[i][0]][homes[i][1]] = ' ';
            booksLeft--;
        }
    }
    if (grid[PLAYER_R][PLAYER_C] == '.') {
        grid[PLAYER_R][PLAYER_C] = ' ';
        booksLeft--;
    }

    coffeeTimer = 0;
    resetActors();
}

void newGame()
{
    level = 1; score = 0; lives = 3;
    loadLevel();
    state = S_PLAY;
    paused = false;
}

// each guard type has its own AI (0 chase, 1 ambush, 2 shy, 3 random)
int chooseGuardDir(Guard& g)
{
    int rev = (g.a.dir < 0) ? -1 : (g.a.dir + 2) % 4;
    int opts[4], n = 0;
    for (int d = 0; d < 4; d++) {
        if (d == rev) continue;
        if (guardOpen(g.a.r + dr[d], g.a.c + dc[d])) opts[n++] = d;
    }
    if (n == 0) {
        if (rev >= 0 && guardOpen(g.a.r + dr[rev], g.a.c + dc[rev])) return rev;
        return -1;
    }

    if (g.fright) {
        if (rand() % 4 == 0) return opts[rand() % n];
        int best = opts[0], bestD = -1;
        for (int i = 0; i < n; i++) {
            int d = opts[i];
            int m = manhattan(g.a.r + dr[d], g.a.c + dc[d], player.r, player.c);
            if (m > bestD) { bestD = m; best = d; }
        }
        return best;
    }

    int tr = player.r, tc = player.c;

    if (g.type == 1 && player.dir >= 0 && manhattan(g.a.r, g.a.c, player.r, player.c) > 4) {
        int pd = player.dir;
        for (int k = 4; k >= 1; k--) {
            int nr = player.r + dr[pd] * k, nc = player.c + dc[pd] * k;
            if (guardOpen(nr, nc)) { tr = nr; tc = nc; break; }
        }
    }
    else if (g.type == 2) {
        if (manhattan(g.a.r, g.a.c, player.r, player.c) < 8) { tr = 18; tc = 1; }
    }
    else if (g.type == 3) {
        if (rand() % 2 == 0) return opts[rand() % n];
    }

    int d = bfsDir(g.a.r, g.a.c, tr, tc, rev);
    if (d < 0) d = opts[rand() % n];
    return d;
}

void updateGuard(Guard& g)
{
    if (g.delay > 0) { g.delay--; return; }

    float sp = 0.07f + 0.01f * (level - 1);
    if (g.fright) sp = 0.05f;

    g.a.t += sp;
    if (g.a.t < 1) return;

    g.a.t = 1;
    g.a.pr = g.a.r; g.a.pc = g.a.c;

    int d = chooseGuardDir(g);
    g.a.dir = d;
    if (d >= 0) {
        g.a.r += dr[d];
        g.a.c += dc[d];
        g.a.t = 0;
    }
}

// player moves smoothly from cell to cell, t = progress 0..1
void updatePlayer()
{

    if (wantDir >= 0 && player.dir >= 0 && wantDir == (player.dir + 2) % 4 && player.t < 1) {
        int tr = player.r, tc = player.c;
        player.r = player.pr; player.c = player.pc;
        player.pr = tr;       player.pc = tc;
        player.t = 1 - player.t;
        player.dir = wantDir;
    }

    float sp = (coffeeTimer > 0) ? 0.20f : 0.13f;
    player.t += sp;
    if (player.t < 1) return;

    player.t = 1;
    player.pr = player.r; player.pc = player.c;

    char& ch = grid[player.r][player.c];
    if (ch == '.') { score += 10; booksLeft--; ch = ' '; }
    else if (ch == 'o') {
        score += 50;
        coffeeTimer = COFFEE_TIME;
        for (int i = 0; i < 4; i++) if (guards[i].delay == 0) guards[i].fright = true;
        ch = ' ';
    }
    else if (ch == 'D') {
        player.c = (player.c == 0) ? COLS - 2 : 1;
        player.pr = player.r; player.pc = player.c;
    }

    if (wantDir >= 0 && playerOpen(player.r + dr[wantDir], player.c + dc[wantDir]))
        player.dir = wantDir;

    if (player.dir >= 0 && playerOpen(player.r + dr[player.dir], player.c + dc[player.dir])) {
        player.r += dr[player.dir];
        player.c += dc[player.dir];
        player.t = 0;
    } else {
        player.dir = -1;
    }
}

// guard touches player: lose life (or guard is eaten if scared)
void checkCollision()
{
    float px = actorCol(player), py = actorRow(player);
    for (int i = 0; i < 4; i++) {
        Guard& g = guards[i];
        if (g.delay > 0) continue;
        float dx = px - actorCol(g.a), dy = py - actorRow(g.a);
        if (dx * dx + dy * dy < 0.40f * 0.40f) {
            if (g.fright) {
                score += 200;
                g.fright = false;
                g.a.r = g.a.pr = g.sr;
                g.a.c = g.a.pc = g.sc;
                g.a.t = 1; g.a.dir = -1;
                g.delay = 150;
            } else {
                lives--;
                state = S_DEAD;
                deadTimer = 90;
                return;
            }
        }
    }
}

void update()
{
    updatePlayer();
    for (int i = 0; i < 4; i++) updateGuard(guards[i]);
    checkCollision();

    if (coffeeTimer > 0) {
        coffeeTimer--;
        if (coffeeTimer == 0)
            for (int i = 0; i < 4; i++) guards[i].fright = false;
    }

    if (state == S_PLAY && booksLeft <= 0)
        state = (level >= 3) ? S_WIN : S_CLEAR;
}

void fillCircle(float x, float y, float r)
{
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= 24; i++) {
        float a = 2 * PI * i / 24;
        glVertex2f(x + r * cosf(a), y + r * sinf(a));
    }
    glEnd();
}

void lineCircle(float x, float y, float r)
{
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 24; i++) {
        float a = 2 * PI * i / 24;
        glVertex2f(x + r * cosf(a), y + r * sinf(a));
    }
    glEnd();
}

void rect(float x1, float y1, float x2, float y2)
{
    glBegin(GL_QUADS);
    glVertex2f(x1, y1); glVertex2f(x2, y1);
    glVertex2f(x2, y2); glVertex2f(x1, y2);
    glEnd();
}

void text(float x, float y, const char* s, void* font)
{
    glRasterPos2f(x, y);
    for (; *s; s++) glutBitmapCharacter(font, *s);
}

void textCenter(float y, const char* s, void* font)
{
    int w = glutBitmapLength(font, (const unsigned char*)s);
    text((WIN_W - w) / 2.0f, y, s, font);
}

// student with graduation cap
void drawStudent(float x, float y, int dir, float s)
{
    y += sinf(tick * 0.4f) * 1.2f * s;

    glColor3f(0.55f, 0.27f, 0.07f);
    rect(x - 12 * s, y - 6 * s, x - 6 * s, y + 4 * s);

    glColor3f(0.2f, 0.45f, 0.9f);
    rect(x - 7 * s, y - 13 * s, x + 7 * s, y - 5 * s);

    glColor3f(1.0f, 0.8f, 0.6f);
    fillCircle(x, y, 10 * s);

    glColor3f(0.1f, 0.1f, 0.1f);
    rect(x - 6 * s, y + 5 * s, x + 6 * s, y + 9 * s);
    glBegin(GL_QUADS);
    glVertex2f(x - 13 * s, y + 9 * s); glVertex2f(x, y + 13 * s);
    glVertex2f(x + 13 * s, y + 9 * s); glVertex2f(x, y + 5.5f * s);
    glEnd();
    glColor3f(1.0f, 0.85f, 0.1f);
    glLineWidth(2);
    glBegin(GL_LINES);
    glVertex2f(x + 10 * s, y + 9 * s); glVertex2f(x + 11 * s, y + 3 * s);
    glEnd();

    float ox = 0, oy = 0;
    if (dir >= 0) { ox = dc[dir] * 1.5f * s; oy = -dr[dir] * 1.5f * s; }
    glColor3f(0, 0, 0);
    fillCircle(x - 3.5f * s + ox, y + 1 * s + oy, 1.8f * s);
    fillCircle(x + 3.5f * s + ox, y + 1 * s + oy, 1.8f * s);

    glLineWidth(1.5f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 6; i++) {
        float a = PI * (1.15f + 0.7f * i / 6.0f);
        glVertex2f(x + 4.5f * s * cosf(a) + ox * 0.5f, y - 2 * s + 4 * s * sinf(a) + oy * 0.5f);
    }
    glEnd();
}

// guard with cap and sun glasses
void drawGuardBody(float x, float y, float cr, float cg, float cb, bool fright, float s)
{
    float leg = sinf(tick * 0.5f) * 2 * s;

    if (fright) {
        bool flash = (coffeeTimer < 100) && ((tick / 8) % 2 == 0);
        if (flash) { cr = 1; cg = 1; cb = 1; }
        else       { cr = 0.2f; cg = 0.3f; cb = 1.0f; }
    }

    glColor3f(0.1f, 0.1f, 0.1f);
    rect(x - 6 * s, y - 13 * s, x - 1 * s, y - 8 * s + leg);
    rect(x + 1 * s, y - 13 * s, x + 6 * s, y - 8 * s - leg);

    glColor3f(cr, cg, cb);
    rect(x - 9 * s, y - 9 * s, x + 9 * s, y + 3 * s);
    glColor3f(0, 0, 0);
    rect(x - 9 * s, y - 4 * s, x + 9 * s, y - 2 * s);

    glColor3f(1.0f, 0.8f, 0.6f);
    fillCircle(x, y + 7 * s, 6.5f * s);

    glColor3f(0.05f, 0.1f, 0.4f);
    rect(x - 7 * s, y + 10 * s, x + 7 * s, y + 14 * s);
    glColor3f(0.0f, 0.0f, 0.2f);
    rect(x - 9 * s, y + 9 * s, x + 9 * s, y + 10.5f * s);
    glColor3f(1.0f, 0.85f, 0.1f);
    fillCircle(x, y + 12 * s, 1.5f * s);

    if (fright) {
        glColor3f(1, 1, 1);
        fillCircle(x - 2.5f * s, y + 7 * s, 2.2f * s);
        fillCircle(x + 2.5f * s, y + 7 * s, 2.2f * s);
        glColor3f(0, 0, 0);
        fillCircle(x - 2.5f * s, y + 7 * s, 0.9f * s);
        fillCircle(x + 2.5f * s, y + 7 * s, 0.9f * s);
    } else {
        glColor3f(0, 0, 0);
        rect(x - 5 * s, y + 6 * s, x + 5 * s, y + 8.5f * s);
    }
}

void drawBook(float x, float y)
{
    glColor3f(0.85f, 0.15f, 0.15f);
    rect(x - 5, y - 4, x + 5, y + 4);
    glColor3f(0.95f, 0.9f, 0.7f);
    rect(x - 3, y - 3, x + 5, y + 3);
    glColor3f(1.0f, 0.8f, 0.1f);
    rect(x - 5, y - 4, x - 3, y + 4);
}

void drawCoffee(float x, float y)
{
    float s = 1.0f + 0.12f * sinf(tick * 0.15f);
    glColor3f(0.45f, 0.25f, 0.1f);
    glBegin(GL_QUADS);
    glVertex2f(x - 6 * s, y - 6 * s); glVertex2f(x + 6 * s, y - 6 * s);
    glVertex2f(x + 8 * s, y + 3 * s); glVertex2f(x - 8 * s, y + 3 * s);
    glEnd();
    glColor3f(0.2f, 0.1f, 0.05f);
    rect(x - 8 * s, y + 1 * s, x + 8 * s, y + 3 * s);
    glColor3f(0.9f, 0.9f, 0.9f);
    glLineWidth(2);
    lineCircle(x + 9 * s, y - 1.5f * s, 3 * s);
    glColor3f(0.9f, 0.9f, 0.95f);
    glLineWidth(1.5f);
    for (int k = -1; k <= 1; k += 2) {
        glBegin(GL_LINE_STRIP);
        for (int i = 0; i <= 6; i++)
            glVertex2f(x + k * 3 + 2 * sinf(i * 1.2f + tick * 0.2f), y + 4 * s + i * 1.3f);
        glEnd();
    }
}

void drawPortal(float x, float y)
{
    glLineWidth(2);
    for (int i = 0; i < 3; i++) {
        float r = 4.0f + i * 4.0f + 1.5f * sinf(tick * 0.2f + i);
        glColor3f(0.8f - 0.2f * i, 0.2f + 0.2f * i, 1.0f);
        lineCircle(x, y, r);
    }
    glColor3f(1, 1, 1);
    for (int i = 0; i < 4; i++) {
        float a = tick * 0.12f + i * PI / 2;
        fillCircle(x + 9 * cosf(a), y + 9 * sinf(a), 1.5f);
    }
}

void drawMaze()
{
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            float x0 = c * TILE, y0 = (ROWS - 1 - r) * TILE;
            float cx = cellX(c), cy = cellY(r);

            if (grid[r][c] == '#') {
                glColor3f(0.05f, 0.07f, 0.30f);
                rect(x0, y0, x0 + TILE, y0 + TILE);

                glColor3f(0.2f, 0.8f, 1.0f);
                glLineWidth(2);
                glBegin(GL_LINES);
                if (inside(r - 1, c) && grid[r - 1][c] != '#') { glVertex2f(x0, y0 + TILE - 1); glVertex2f(x0 + TILE, y0 + TILE - 1); }
                if (inside(r + 1, c) && grid[r + 1][c] != '#') { glVertex2f(x0, y0 + 1);        glVertex2f(x0 + TILE, y0 + 1); }
                if (inside(r, c - 1) && grid[r][c - 1] != '#') { glVertex2f(x0 + 1, y0);        glVertex2f(x0 + 1, y0 + TILE); }
                if (inside(r, c + 1) && grid[r][c + 1] != '#') { glVertex2f(x0 + TILE - 1, y0); glVertex2f(x0 + TILE - 1, y0 + TILE); }
                glEnd();
            }
            else if (grid[r][c] == '.') drawBook(cx, cy);
            else if (grid[r][c] == 'o') drawCoffee(cx, cy);
            else if (grid[r][c] == 'D') drawPortal(cx, cy);
        }
}

// level 3 night mode: dark except near the player
void drawFog()
{
    float pxc = actorCol(player), pyr = actorRow(player);
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            float d = sqrtf((r - pyr) * (r - pyr) + (c - pxc) * (c - pxc));
            float a = (d - 2.5f) / 2.5f;
            if (a <= 0) continue;
            if (a > 0.95f) a = 0.95f;
            glColor4f(0, 0, 0.02f, a);
            rect(c * TILE, (ROWS - 1 - r) * TILE, c * TILE + TILE, (ROWS - 1 - r) * TILE + TILE);
        }
}

void drawActors()
{
    for (int i = 0; i < 4; i++) {
        Guard& g = guards[i];
        drawGuardBody(cellX(actorCol(g.a)), cellY(actorRow(g.a)),
                      g.cr, g.cg, g.cb, g.fright, 1.0f);
    }

    float s = 1.0f;
    if (state == S_DEAD) s = deadTimer / 90.0f;
    drawStudent(cellX(actorCol(player)), cellY(actorRow(player)), player.dir, s);
}

void drawHUD()
{
    glColor3f(0.0f, 0.0f, 0.08f);
    rect(0, ROWS * TILE, WIN_W, WIN_H);
    glColor3f(0.2f, 0.8f, 1.0f);
    glLineWidth(2);
    glBegin(GL_LINES);
    glVertex2f(0, ROWS * TILE); glVertex2f(WIN_W, ROWS * TILE);
    glEnd();

    char buf[64];
    float ty = ROWS * TILE + 35;

    glColor3f(1.0f, 0.85f, 0.1f);
    text(10, ty, "CAMPUS ESCAPE", GLUT_BITMAP_HELVETICA_18);

    glColor3f(1, 1, 1);
    sprintf(buf, "Score: %d", score);
    text(175, ty, buf, GLUT_BITMAP_HELVETICA_18);
    sprintf(buf, "Level: %d", level);
    text(290, ty, buf, GLUT_BITMAP_HELVETICA_18);
    sprintf(buf, "Books: %d", booksLeft);
    text(375, ty, buf, GLUT_BITMAP_HELVETICA_18);

    for (int i = 0; i < lives; i++)
        drawStudent(WIN_W - 25 - i * 26, ROWS * TILE + 30, -1, 0.7f);

    if (coffeeTimer > 0) {
        glColor3f(0.45f, 0.25f, 0.1f);
        rect(10, ROWS * TILE + 8, 10 + 150.0f * coffeeTimer / COFFEE_TIME, ROWS * TILE + 14);
        glColor3f(0.9f, 0.9f, 0.9f);
        text(170, ROWS * TILE + 7, "COFFEE POWER", GLUT_BITMAP_HELVETICA_12);
    }
}

void dim()
{
    glColor4f(0, 0, 0.05f, 0.75f);
    rect(0, 0, WIN_W, WIN_H);
}

void drawMenu()
{
    glColor3f(0.05f, 0.07f, 0.30f);
    rect(0, 0, WIN_W, 30);
    rect(0, WIN_H - 30, WIN_W, WIN_H);
    glColor3f(0.2f, 0.8f, 1.0f);
    glLineWidth(3);
    glBegin(GL_LINES);
    glVertex2f(0, 30); glVertex2f(WIN_W, 30);
    glVertex2f(0, WIN_H - 30); glVertex2f(WIN_W, WIN_H - 30);
    glEnd();

    glColor3f(1.0f, 0.85f, 0.1f);
    textCenter(WIN_H - 100, "CAMPUS ESCAPE", GLUT_BITMAP_TIMES_ROMAN_24);
    glColor3f(0.7f, 0.9f, 1.0f);
    textCenter(WIN_H - 130, "CSE 3102 Computer Graphics - Final Project", GLUT_BITMAP_HELVETICA_12);

    float m = sinf(tick * 0.05f) * 60;
    drawStudent(WIN_W / 2.0f + m, WIN_H - 210, m > 0 ? 1 : 3, 2.2f);
    drawGuardBody(WIN_W / 2.0f + m - 90, WIN_H - 215, 0.9f, 0.1f, 0.1f, false, 1.8f);
    drawGuardBody(WIN_W / 2.0f + m - 150, WIN_H - 215, 1.0f, 0.4f, 0.7f, false, 1.8f);

    glColor3f(1, 1, 1);
    textCenter(WIN_H - 290, "You are a student inside the campus.", GLUT_BITMAP_HELVETICA_18);
    textCenter(WIN_H - 315, "Collect all the BOOKS. Do not get caught by the GUARDS!", GLUT_BITMAP_HELVETICA_18);

    drawBook(70, WIN_H - 365);   glColor3f(1, 1, 1); text(95, WIN_H - 370, "Book = 10 points", GLUT_BITMAP_HELVETICA_12);
    drawCoffee(70, WIN_H - 395); glColor3f(1, 1, 1); text(95, WIN_H - 400, "Coffee = fast you, slow and scared guards (catch = 200)", GLUT_BITMAP_HELVETICA_12);
    drawPortal(70, WIN_H - 425); glColor3f(1, 1, 1); text(95, WIN_H - 430, "Portal door = teleport to the other side", GLUT_BITMAP_HELVETICA_12);

    glColor3f(0.6f, 1.0f, 0.6f);
    textCenter(WIN_H - 470, "Move : Arrow keys or W A S D      Pause : P      Exit : ESC", GLUT_BITMAP_HELVETICA_12);

    if ((tick / 25) % 2 == 0) {
        glColor3f(1.0f, 0.85f, 0.1f);
        textCenter(WIN_H - 520, "Press ENTER to start", GLUT_BITMAP_HELVETICA_18);
    }
}

void display()
{
    glClear(GL_COLOR_BUFFER_BIT);

    if (state == S_MENU) {
        drawMenu();
    } else {
        drawMaze();
        drawActors();
        if (level == 3) drawFog();
        drawHUD();

        if (paused) {
            dim();
            glColor3f(1, 1, 1);
            textCenter(WIN_H / 2.0f, "PAUSED  (press P)", GLUT_BITMAP_TIMES_ROMAN_24);
        }
        if (state == S_CLEAR) {
            dim();
            glColor3f(0.3f, 1.0f, 0.4f);
            textCenter(WIN_H / 2.0f + 20, "LEVEL CLEARED!", GLUT_BITMAP_TIMES_ROMAN_24);
            glColor3f(1, 1, 1);
            textCenter(WIN_H / 2.0f - 15, "Press ENTER for the next level", GLUT_BITMAP_HELVETICA_18);
        }
        if (state == S_OVER) {
            dim();
            char buf[64];
            glColor3f(1.0f, 0.3f, 0.3f);
            textCenter(WIN_H / 2.0f + 20, "GAME OVER - You were caught!", GLUT_BITMAP_TIMES_ROMAN_24);
            glColor3f(1, 1, 1);
            sprintf(buf, "Final score: %d", score);
            textCenter(WIN_H / 2.0f - 15, buf, GLUT_BITMAP_HELVETICA_18);
            textCenter(WIN_H / 2.0f - 45, "Press R to play again", GLUT_BITMAP_HELVETICA_18);
        }
        if (state == S_WIN) {
            dim();
            char buf[64];
            glColor3f(1.0f, 0.85f, 0.1f);
            textCenter(WIN_H / 2.0f + 20, "YOU GRADUATED! YOU WIN!", GLUT_BITMAP_TIMES_ROMAN_24);
            glColor3f(1, 1, 1);
            sprintf(buf, "Final score: %d", score);
            textCenter(WIN_H / 2.0f - 15, buf, GLUT_BITMAP_HELVETICA_18);
            textCenter(WIN_H / 2.0f - 45, "Press R to play again", GLUT_BITMAP_HELVETICA_18);
        }
    }
    glutSwapBuffers();
}

void keyboard(unsigned char k, int, int)
{
    if (k == 27) exit(0);

    if (k == 13) {
        if (state == S_MENU) newGame();
        else if (state == S_CLEAR) { level++; loadLevel(); state = S_PLAY; }
    }
    if (k == 'r' || k == 'R') newGame();
    if ((k == 'p' || k == 'P') && state == S_PLAY) paused = !paused;

    if (k == 'w' || k == 'W') wantDir = 0;
    if (k == 'd' || k == 'D') wantDir = 1;
    if (k == 's' || k == 'S') wantDir = 2;
    if (k == 'a' || k == 'A') wantDir = 3;
}

void special(int k, int, int)
{
    if (k == GLUT_KEY_UP)    wantDir = 0;
    if (k == GLUT_KEY_RIGHT) wantDir = 1;
    if (k == GLUT_KEY_DOWN)  wantDir = 2;
    if (k == GLUT_KEY_LEFT)  wantDir = 3;
}

void timer(int)
{
    tick++;
    if (state == S_PLAY && !paused) {
        update();
    }
    else if (state == S_DEAD) {
        deadTimer--;
        if (deadTimer <= 0) {
            if (lives <= 0) state = S_OVER;
            else { resetActors(); coffeeTimer = 0; state = S_PLAY; }
        }
    }
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void reshape(int w, int h)
{
    glViewport(0, 0, w, h);
}

void init()
{
    glClearColor(0.0f, 0.0f, 0.05f, 1.0f);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);

    loadLevel();
}

int main(int argc, char** argv)
{
    srand((unsigned)time(NULL));

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIN_W, WIN_H);
    glutInitWindowPosition(100, 20);
    glutCreateWindow("Campus Escape - CSE 3102 Computer Graphics");

    init();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(special);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
    return 0;
}
