// ============================================================
//  SANDBOX SHOOTER 3D v2.00 — homebrew шутер-песочница для PS Vita
//  Умный ИИ + 3D оружие + перезарядка + большие уровни (24x24)
//
//  Управление:
//    Левый стик      — движение
//    Правый стик     — поворот камеры
//    R               — выстрел (автоматический для АК-47)
//    L               — поворот влево (доп.)
//    D-Pad <- / ->   — смена оружия
//    D-Pad Вниз      — перезарядка
//    Круг            — рывок (dash)
//    Квадрат         — разрушить стену
//    Треугольник     — построить стену
//    SELECT          — перезапуск уровня
//    START           — выход
// ============================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vita2d.h>
#include <psp2/ctrl.h>
#include <psp2/audioout.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define SCREEN_W    960
#define SCREEN_H    544
#define MAP_W       24
#define MAP_H       24
#define FOV         1.15f
#define TEX_SIZE    64
#define MAX_ENEMIES 10
#define NUM_VOICES  16
#define SAMPLE_RATE 44100

// ---------------- карты уровней (24x24) ----------------
static const char *g_maps[3][MAP_H] = {
 { // Уровень 1: Комнаты и колонны
    "111111111111111111111111",
    "100000000000000000000001",
    "102200000000000000000201",
    "102000000000000000000201",
    "100000000000000000000001",
    "100000001111000011110001",
    "100000001000000000010001",
    "100333001000000000010001",
    "100300001000000000010001",
    "100300000000000000000001",
    "100000000000000000000001",
    "100000001111000011110001",
    "100000001000000000010001",
    "100000000000000000000001",
    "100000000000000000000001",
    "100444001000000000010001",
    "100400001000000000010001",
    "100400001111000011110001",
    "100000000000000000000001",
    "100000000000000000000001",
    "100000000000000000000001",
    "102200000000000000000201",
    "102000000000000000000201",
    "111111111111111111111111"
 },
 { // Уровень 2: Лабиринт
    "222222222222222222222222",
    "200000000000000000000002",
    "200111000000000000011102",
    "200100000000000000000102",
    "200100000000000000000102",
    "200000000000000000000002",
    "200000000000000000000002",
    "200333000000000000033302",
    "200300000000000000000302",
    "200300000000000000000302",
    "200000000000000000000002",
    "200000000000000000000002",
    "200444000000000000044402",
    "200400000000000000000402",
    "200400000000000000000402",
    "200000000000000000000002",
    "200000000000000000000002",
    "200111000000000000011102",
    "200100000000000000000102",
    "200100000000000000000102",
    "200000000000000000000002",
    "200000000000000000000002",
    "200000000000000000000002",
    "222222222222222222222222"
 },
 { // Уровень 3: Открытая арена
    "333333333333333333333333",
    "300000000000000000000003",
    "300000000000000000000003",
    "300011000000000000110003",
    "300010000000000000010003",
    "300010000000000000010003",
    "300000000000000000000003",
    "300000000000000000000003",
    "300022000000000000220003",
    "300020000000000000020003",
    "300020000000000000020003",
    "300000000000000000000003",
    "300000000000000000000003",
    "300044000000000000440003",
    "300040000000000000040003",
    "300040000000000000040003",
    "300000000000000000000003",
    "300000000000000000000003",
    "300011000000000000110003",
    "300010000000000000010003",
    "300010000000000000010003",
    "300000000000000000000003",
    "300000000000000000000003",
    "333333333333333333333333"
 }
};

static int g_map[MAP_H][MAP_W];

typedef struct { 
    float x, y; 
    int hp; 
    int alive; 
    float attackCd;
    int los; // Line of sight
    float strafeDir;
    float strafeTimer;
} Enemy;

static Enemy g_enemies[MAX_ENEMIES];

// ---------------- состояние игрока ----------------
static float g_px = 2.5f, g_py = 2.5f;
static float g_ang = 0.0f;
static float g_hp = 100.0f;
static int   g_weapon = 0;
static float g_shootCd = 0.0f;
static float g_flash = 0.0f;
static float g_hurtFlash = 0.0f;
static float g_dashT = 0.0f, g_dashCd = 0.0f;
static int   g_level = 0;
static int   g_loop = 0;
static float g_winTimer = 0.0f;

static int   g_mag[3] = { 12, 30, 8 }; // Патроны в магазинах
static int   g_reloading = 0;
static float g_reloadTimer = 0.0f;
static float g_recoil = 0.0f;          // Отдача 3D оружия
static float g_gunBob = 0.0f;          // Покачивание
static int   g_prevButtons = 0;

static vita2d_pgf *g_font;

// ---------------- оружие ----------------
typedef struct {
    const char *name;
    float cd;        // перезарядка между выстрелами
    int   dmg;
    int   autoFire;
    int   pellets;   // дробин
    int   magSize;   // размер магазина
    float reloadTime;
    float sndDur;
    float sndAmp;
    float recoilAmt;
} Weapon;

static const Weapon g_weapons[3] = {
    { "PISTOL",  0.25f, 35, 0, 1, 12, 1.2f, 0.08f, 0.6f, 4.0f },
    { "AK-47",   0.09f, 22, 1, 1, 30, 2.0f, 0.06f, 0.5f, 2.0f },
    { "SHOTGUN", 0.80f, 20, 0, 6, 8,  2.5f, 0.20f, 0.8f, 10.0f }
};

static SceCtrlData g_pad;

// ---------------- звук ----------------
typedef struct {
    volatile int   active;
    volatile float amp;
    volatile float decay;
    volatile float freq;
    volatile float freqDelta;
    volatile float phase;
    volatile int   noise;
    volatile unsigned rng;
} Voice;

static Voice g_voices[NUM_VOICES];
static volatile int g_audioRunning = 1;

static void triggerSound(float freq, float dur, int noise, float sweepTo, float amp){
    for (int i = 0; i < NUM_VOICES; i++){
        Voice *v = &g_voices[i];
        if (v->active) continue;
        v->active = 0;
        v->amp = amp;
        v->decay = powf(0.001f, 1.0f / (dur * SAMPLE_RATE));
        v->freq = freq;
        v->freqDelta = (sweepTo > 0) ? (sweepTo - freq) / dur : 0.0f;
        v->phase = 0.0f;
        v->noise = noise;
        v->rng = 12345u + (unsigned)(freq * 7.0f);
        v->active = 1;
        return;
    }
}

static int audioThread(SceSize argc, void *argv){
    (void)argc; (void)argv;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, 1024,
                                   SAMPLE_RATE, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) return sceKernelExitDeleteThread(0);

    static int16_t buf[1024 * 2];
    while (g_audioRunning){
        for (int i = 0; i < 1024; i++){
            float s = 0.0f;
            for (int v = 0; v < NUM_VOICES; v++){
                Voice *vo = &g_voices[v];
                if (!vo->active) continue;
                float smp;
                if (vo->noise){
                    vo->rng = vo->rng * 1664525u + 1013904223u;
                    smp = ((float)(vo->rng >> 16) / 32768.0f - 1.0f);
                } else {
                    vo->phase += vo->freq * 2.0f * (float)M_PI / SAMPLE_RATE;
                    if (vo->phase > 2.0f * (float)M_PI) vo->phase -= 2.0f * (float)M_PI;
                    smp = sinf(vo->phase);
                }
                s += smp * vo->amp;
                vo->freq += vo->freqDelta / SAMPLE_RATE;
                vo->amp *= vo->decay;
                if (vo->amp < 0.001f) vo->active = 0;
            }
            s *= 0.5f;
            if (s > 1.0f) s = 1.0f;
            if (s < -1.0f) s = -1.0f;
            int16_t out = (int16_t)(s * 12000);
            buf[i*2]   = out;
            buf[i*2+1] = out;
        }
        sceAudioOutOutput(port, buf);
    }
    return sceKernelExitDeleteThread(0);
}

// ---------------- текстуры ----------------
static vita2d_texture *g_tex[4];
static vita2d_texture *g_texDark[4];
static unsigned g_lcg = 12345;
static unsigned lcg(void){ g_lcg = g_lcg * 1664525u + 1013904223u; return g_lcg >> 16; }

static vita2d_texture *makeTex(const uint32_t *pix, float shade){
    vita2d_texture *t = vita2d_create_empty_texture(TEX_SIZE, TEX_SIZE);
    uint32_t *dst = (uint32_t *)vita2d_texture_get_datap(t);
    for (int i = 0; i < TEX_SIZE * TEX_SIZE; i++){
        uint32_t p = pix[i];
        unsigned r = (p & 0xFF) * shade;
        unsigned g = ((p >> 8) & 0xFF) * shade;
        unsigned b = ((p >> 16) & 0xFF) * shade;
        dst[i] = RGBA8(r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b, 255);
    }
    return t;
}

static void genTexture(int type, uint32_t *pix){
    for (int y = 0; y < TEX_SIZE; y++){
        for (int x = 0; x < TEX_SIZE; x++){
            unsigned n = lcg() % 24;
            uint32_t c;
            switch (type){
                case 0: { // кирпич
                    int row = y / 8, bx = (x + (row % 2) * 8) % TEX_SIZE;
                    if (y % 8 == 0 || bx % 16 == 0) c = RGBA8(85 + n/4, 80 + n/4, 78 + n/4, 255);
                    else c = RGBA8(150 + n, 62 + n/2, 45 + n/3, 255);
                    break; }
                case 1: { // камень
                    int tx = x / 16, ty = y / 16;
                    int base = ((tx + ty) % 2) ? 110 : 95;
                    if (x % 16 == 0 || y % 16 == 0) base -= 30;
                    c = RGBA8(base + n, base + n, base + n + 4, 255);
                    break; }
                case 2: { // техно-панель
                    c = RGBA8(55 + n/3, 68 + n/3, 92 + n/3, 255);
                    if (y == 31 || y == 32) c = RGBA8(120, 140, 170, 255);
                    if ((x % 16 < 2) && (y % 16 < 2)) c = RGBA8(160, 175, 200, 255);
                    if ((x/8 + y/8) % 7 == 0) c = RGBA8(90, 200, 220, 255);
                    break; }
                default: { // дерево
                    int plank = x / 16;
                    int base = 105 + (plank % 3) * 14;
                    int grain = (int)(sinf(y * 0.6f + plank * 2.0f) * 10.0f);
                    c = RGBA8(base + grain + n/3, 68 + grain/2 + n/4, 36 + n/5, 255);
                    if (x % 16 == 0) c = RGBA8(50, 34, 20, 255);
                    break; }
            }
            pix[y * TEX_SIZE + x] = c;
        }
    }
}

static void initTextures(void){
    static uint32_t pix[TEX_SIZE * TEX_SIZE];
    for (int i = 0; i < 4; i++){
        genTexture(i, pix);
        g_tex[i] = makeTex(pix, 1.0f);
        g_texDark[i] = makeTex(pix, 0.66f);
    }
}

// ---------------- утилиты ----------------
static float clampf(float v, float a, float b){ return v<a?a:(v>b?b:v); }

static float angleDiff(float a, float b){
    float d = a - b;
    while (d >  (float)M_PI) d -= 2.0f * (float)M_PI;
    while (d < -(float)M_PI) d += 2.0f * (float)M_PI;
    return d;
}

static int isWall(int mx, int my){
    if (mx < 0 || my < 0 || mx >= MAP_W || my >= MAP_H) return 1;
    return g_map[my][mx] != 0;
}

// ---------------- рейкаст ----------------
static float castRay(float ang, int *wallType, int *side, float *wallXOut){
    float rdx = cosf(ang), rdy = sinf(ang);
    int mx = (int)g_px, my = (int)g_py;

    float ddx = (rdx == 0) ? 1e30f : fabsf(1.0f / rdx);
    float ddy = (rdy == 0) ? 1e30f : fabsf(1.0f / rdy);

    int stepX, stepY;
    float sdx, sdy;
    if (rdx < 0){ stepX = -1; sdx = (g_px - mx) * ddx; }
    else        { stepX =  1; sdx = (mx + 1.0f - g_px) * ddx; }
    if (rdy < 0){ stepY = -1; sdy = (g_py - my) * ddy; }
    else        { stepY =  1; sdy = (my + 1.0f - g_py) * ddy; }

    int hit = 0, s = 0, wt = 1;
    float dist = 0;
    for (int i = 0; i < 64; i++){
        if (sdx < sdy){ sdx += ddx; mx += stepX; s = 0; }
        else         { sdy += ddy; my += stepY; s = 1; }
        if (isWall(mx, my)){ hit = 1; wt = g_map[my][mx]; break; }
    }
    if (hit) dist = (s == 0) ? (sdx - ddx) : (sdy - ddy);
    else     dist = 64.0f;
    if (dist < 0.01f) dist = 0.01f;

    if (wallXOut){
        float wx = (s == 0) ? (g_py + dist * rdy) : (g_px + dist * rdx);
        *wallXOut = wx - floorf(wx);
    }
    if (wallType) *wallType = wt;
    if (side)     *side = s;
    return dist;
}

// ---------------- уровни ----------------
static int cellFreeForSpawn(int mx, int my){
    if (isWall(mx, my)) return 0;
    if (mx == (int)g_px && my == (int)g_py) return 0;
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (g_enemies[i].alive && (int)g_enemies[i].x == mx && (int)g_enemies[i].y == my) return 0;
    return 1;
}

static void loadLevel(void){
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++)
            g_map[y][x] = g_maps[g_level][y][x] - '0';

    g_px = 1.5f; g_py = 1.5f; g_ang = 0.0f;
    g_hp = 100.0f;
    g_winTimer = 0.0f;
    g_reloading = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) g_enemies[i].alive = 0;

    int count = 4 + g_level * 2 + g_loop * 2; 
    if (count > MAX_ENEMIES) count = MAX_ENEMIES;
    
    int placed = 0, guard = 0;
    while (placed < count && guard++ < 500){
        int mx = 1 + rand() % (MAP_W - 2);
        int my = 1 + rand() % (MAP_H - 2);
        if (!cellFreeForSpawn(mx, my)) continue;
        g_enemies[placed].x = mx + 0.5f;
        g_enemies[placed].y = my + 0.5f;
        g_enemies[placed].hp = 100;
        g_enemies[placed].alive = 1;
        g_enemies[placed].attackCd = 1.0f + (rand()%100)/100.0f;
        g_enemies[placed].strafeTimer = 0;
        g_enemies[placed].strafeDir = 1.0f;
        g_enemies[placed].los = 0;
        placed++;
    }
}

// ---------------- песочница ----------------
static void editWall(int build){
    float rdx = cosf(g_ang), rdy = sinf(g_ang);
    int mx = (int)g_px, my = (int)g_py;
    float ddx = (rdx == 0) ? 1e30f : fabsf(1.0f / rdx);
    float ddy = (rdy == 0) ? 1e30f : fabsf(1.0f / rdy);
    int stepX, stepY;
    float sdx, sdy;
    if (rdx < 0){ stepX=-1; sdx=(g_px-mx)*ddx; } else { stepX=1; sdx=(mx+1.0f-g_px)*ddx; }
    if (rdy < 0){ stepY=-1; sdy=(g_py-my)*ddy; } else { stepY=1; sdy=(my+1.0f-g_py)*ddy; }

    int lastX = mx, lastY = my;
    for (int i = 0; i < 64; i++){
        if (sdx < sdy){ sdx += ddx; mx += stepX; }
        else         { sdy += ddy; my += stepY; }
        if (isWall(mx, my)){
            if (build){
                if (cellFreeForSpawn(lastX, lastY)){
                    g_map[lastY][lastX] = 1 + rand() % 4;
                    triggerSound(1100.0f, 0.06f, 0, 1500.0f, 0.35f);
                }
            } else if (mx > 0 && my > 0 && mx < MAP_W-1 && my < MAP_H-1){
                g_map[my][mx] = 0;
                triggerSound(200.0f, 0.20f, 0, 60.0f, 0.5f);
                triggerSound(0.0f, 0.15f, 1, 0.0f, 0.4f);
            }
            return;
        }
        lastX = mx; lastY = my;
    }
}

// ---------------- стрельба ----------------
static int hitscan(float ang, int dmg){
    int best = -1;
    float bestDist = 1e9f;
    for (int i = 0; i < MAX_ENEMIES; i++){
        if (!g_enemies[i].alive) continue;
        float ex = g_enemies[i].x - g_px, ey = g_enemies[i].y - g_py;
        float dist = sqrtf(ex*ex + ey*ey);
        if (dist < 0.3f) continue;
        float diff = fabsf(angleDiff(atan2f(ey, ex), ang));
        if (diff < atan2f(0.45f, dist) && dist < bestDist){
            int wt, sd; float wx;
            float wallD = castRay(atan2f(ey, ex), &wt, &sd, &wx);
            if (wallD > dist - 0.2f){ best = i; bestDist = dist; }
        }
    }
    if (best >= 0){
        g_enemies[best].hp -= dmg;
        if (g_enemies[best].hp <= 0){
            g_enemies[best].alive = 0;
            triggerSound(500.0f, 0.35f, 0, 80.0f, 0.5f);
        } else {
            triggerSound(880.0f, 0.07f, 0, 0.0f, 0.4f);
        }
    }
    return best;
}

static void reload(void){
    if (g_reloading || g_mag[g_weapon] == g_weapons[g_weapon].magSize) return;
    g_reloading = 1;
    g_reloadTimer = g_weapons[g_weapon].reloadTime;
    triggerSound(800.0f, 0.1f, 0, 600.0f, 0.3f);
}

static void shoot(void){
    if (g_shootCd > 0.0f || g_reloading) return;
    const Weapon *w = &g_weapons[g_weapon];

    if (g_mag[g_weapon] <= 0) {
        triggerSound(1200.0f, 0.05f, 0, 0.0f, 0.3f);
        reload();
        return;
    }

    g_mag[g_weapon]--;
    g_shootCd = w->cd;
    g_flash = (g_weapon == 1) ? 0.05f : 0.08f;
    g_recoil = w->recoilAmt;

    if (g_weapon == 1) {
        triggerSound(0.0f, w->sndDur, 1, 0.0f, w->sndAmp);
        triggerSound(180.0f, 0.1f, 0, 80.0f, 0.4f);
    } else {
        triggerSound(0.0f, w->sndDur, 1, 0.0f, w->sndAmp);
    }

    for (int p = 0; p < w->pellets; p++){
        float spread = (w->pellets > 1) ? 0.1f : 0.02f;
        if (g_weapon == 1 && g_mag[g_weapon] < 10) spread = 0.06f; // AK accuracy drops when spraying
        float a = g_ang + ((rand()%2000)/1000.0f - 1.0f) * spread;
        hitscan(a, w->dmg);
    }

    if (g_mag[g_weapon] <= 0 && !g_reloading) {
        reload();
    }
}

// ---------------- логика ----------------
static void update(float dt){
    sceCtrlPeekBufferPositive(0, &g_pad, 1);

    if (g_pad.buttons & SCE_CTRL_START) sceKernelExitProcess(0);
    if (g_pad.buttons & SCE_CTRL_SELECT) loadLevel();

    if (g_pad.buttons & SCE_CTRL_LEFT && !(g_prevButtons & SCE_CTRL_LEFT)){
        g_weapon = (g_weapon + 2) % 3;
        g_reloading = 0; g_reloadTimer = 0;
        triggerSound(700.0f, 0.05f, 0, 950.0f, 0.3f);
    }
    if (g_pad.buttons & SCE_CTRL_RIGHT && !(g_prevButtons & SCE_CTRL_RIGHT)){
        g_weapon = (g_weapon + 1) % 3;
        g_reloading = 0; g_reloadTimer = 0;
        triggerSound(700.0f, 0.05f, 0, 950.0f, 0.3f);
    }
    
    if (g_pad.buttons & SCE_CTRL_DOWN && !(g_prevButtons & SCE_CTRL_DOWN)){
        reload();
    }

    // поворот
    float rot = ((int)g_pad.rx - 128) / 128.0f;
    if (g_pad.buttons & SCE_CTRL_LTRIGGER) rot -= 1.0f;
    g_ang += rot * 2.4f * dt;

    // движение
    float fwd = -((int)g_pad.ly - 128) / 128.0f;
    float str =  ((int)g_pad.lx - 128) / 128.0f;
    if (fabsf(fwd) < 0.15f) fwd = 0;
    if (fabsf(str) < 0.15f) str = 0;

    float speed = sqrtf(fwd*fwd + str*str);
    if (speed > 0.1f) {
        g_gunBob += dt * 15.0f;
    } else {
        g_gunBob += dt * 2.0f;
    }

    float spd = 3.0f * dt;
    if (g_dashT > 0){
        g_dashT -= dt;
        spd = 9.0f * dt;
        fwd = 1.0f; str = 0;
    }
    if (g_dashCd > 0) g_dashCd -= dt;

    float ca = cosf(g_ang), sa = sinf(g_ang);
    float dx = (ca * fwd - sa * str) * spd;
    float dy = (sa * fwd + ca * str) * spd;
    float r = 0.25f;
    if (!isWall((int)(g_px + dx + (dx > 0 ? r : -r)), (int)g_py)) g_px += dx;
    if (!isWall((int)g_px, (int)(g_py + dy + (dy > 0 ? r : -r)))) g_py += dy;

    if (g_pad.buttons & SCE_CTRL_CIRCLE && g_dashCd <= 0 && g_dashT <= 0){
        g_dashT = 0.18f;
        g_dashCd = 1.2f;
        triggerSound(300.0f, 0.18f, 0, 760.0f, 0.35f);
    }

    // Стрельба
    int justPressedR = (g_pad.buttons & SCE_CTRL_RTRIGGER) && !(g_prevButtons & SCE_CTRL_RTRIGGER);
    if (g_weapons[g_weapon].autoFire) {
        if (g_pad.buttons & SCE_CTRL_RTRIGGER) shoot();
    } else {
        if (justPressedR) shoot();
    }

    if (g_pad.buttons & SCE_CTRL_SQUARE)   editWall(0);
    if (g_pad.buttons & SCE_CTRL_TRIANGLE) editWall(1);

    if (g_shootCd > 0)   g_shootCd   -= dt;
    if (g_flash > 0)     g_flash     -= dt;
    if (g_hurtFlash > 0) g_hurtFlash -= dt;
    if (g_recoil > 0)    g_recoil    -= dt * 20.0f;

    if (g_reloading) {
        g_reloadTimer -= dt;
        if (g_reloadTimer <= 0) {
            g_reloading = 0;
            g_mag[g_weapon] = g_weapons[g_weapon].magSize;
            triggerSound(1200.0f, 0.05f, 0, 1000.0f, 0.4f);
        }
    }

    // враги (Умный ИИ)
    float enemySpd = 1.2f + 0.15f * g_level + 0.1f * g_loop;
    int aliveCount = 0;
    for (int i = 0; i < MAX_ENEMIES; i++){
        if (!g_enemies[i].alive) continue;
        aliveCount++;
        Enemy *e = &g_enemies[i];
        float ex = g_px - e->x, ey = g_py - e->y;
        float dist = sqrtf(ex*ex + ey*ey);

        int wt, sd; float wx;
        float wallD = castRay(atan2f(ey, ex), &wt, &sd, &wx);
        e->los = (wallD > dist - 0.2f);

        if (e->los && dist < 8.0f) {
            // Атака и стрейф
            e->attackCd -= dt;
            if (e->attackCd <= 0) {
                e->attackCd = 1.5f + (rand()%100)/100.0f;
                g_hp -= 12.0f;
                g_hurtFlash = 0.2f;
                triggerSound(0.0f, 0.1f, 1, 0.0f, 0.4f); // звук выстрела врага
            }
            // Стрейф в стороны
            e->strafeTimer -= dt;
            if (e->strafeTimer <= 0) {
                e->strafeTimer = 1.0f + (rand()%100)/100.0f;
                e->strafeDir = (rand()%2 == 0) ? 1.0f : -1.0f;
            }
            float strafeAng = atan2f(ey, ex) + (M_PI/2.0f) * e->strafeDir;
            float mx2 = cosf(strafeAng) * enemySpd * 0.7f * dt;
            float my2 = sinf(strafeAng) * enemySpd * 0.7f * dt;
            if (!isWall((int)(e->x + mx2), (int)e->y)) e->x += mx2;
            if (!isWall((int)e->x, (int)(e->y + my2))) e->y += my2;

            // Пятится, если слишком близко
            if (dist < 2.5f) {
                float mx3 = -ex / dist * enemySpd * dt;
                float my3 = -ey / dist * enemySpd * dt;
                if (!isWall((int)(e->x + mx3), (int)e->y)) e->x += mx3;
                if (!isWall((int)e->x, (int)(e->y + my3))) e->y += my3;
            }
        } else {
            // Преследование
            float step = enemySpd * dt;
            float mx2 = ex / dist * step;
            float my2 = ey / dist * step;
            if (!isWall((int)(e->x + mx2), (int)e->y)) e->x += mx2;
            if (!isWall((int)e->x, (int)(e->y + my2))) e->y += my2;
        }

        if (dist < 1.1f && e->los){
            g_hp -= 15.0f * dt;
            g_hurtFlash = 0.15f;
        }
    }

    // победа на уровне
    if (aliveCount == 0 && g_winTimer <= 0.0f && g_hp > 0){
        g_winTimer = 1.6f;
        triggerSound(400.0f, 0.45f, 0, 1500.0f, 0.5f);
    }
    if (g_winTimer > 0.0f){
        g_winTimer -= dt;
        if (g_winTimer <= 0.0f){
            g_level++;
            if (g_level > 2){ g_level = 0; g_loop++; }
            loadLevel();
        }
    }

    if (g_hp <= 0.0f){
        triggerSound(300.0f, 0.5f, 0, 60.0f, 0.6f);
        loadLevel();
    }

    g_prevButtons = g_pad.buttons;
}

// ---------------- отрисовка ----------------
static void drawEnemy(const Enemy *e){
    float ex = e->x - g_px, ey = e->y - g_py;
    float dist = sqrtf(ex*ex + ey*ey);
    if (dist < 0.15f) return;

    float ang = atan2f(ey, ex);
    float rel = angleDiff(ang, g_ang);
    if (fabsf(rel) > FOV * 0.75f) return;

    int wt, sd; float wx;
    float wallD = castRay(ang, &wt, &sd, &wx);
    if (wallD < dist - 0.3f) return;

    float sx = (0.5f + rel / FOV) * SCREEN_W;
    float h  = clampf(SCREEN_H / dist, 8, SCREEN_H * 2);
    float w  = h * 0.45f;
    float fog = 1.0f / (1.0f + dist * 0.12f);
    int bodyR = (int)(170 * fog), bodyG = (int)(40 * fog), bodyB = (int)(40 * fog);

    float top = SCREEN_H/2.0f - h/2.0f;
    vita2d_draw_rectangle((int)(sx - w/2),     (int)(top + h*0.35f), (int)w, (int)(h*0.65f),
                          RGBA8(bodyR, bodyG, bodyB, 255));
    vita2d_draw_rectangle((int)(sx - w*0.32f), (int)top, (int)(w*0.64f), (int)(h*0.38f),
                          RGBA8((int)(220*fog), (int)(180*fog), (int)(150*fog), 255));
    vita2d_draw_rectangle((int)(sx - w*0.2f),  (int)(top + h*0.12f), (int)(w*0.12f), (int)(h*0.08f), RGBA8(0,0,0,255));
    vita2d_draw_rectangle((int)(sx + w*0.08f), (int)(top + h*0.12f), (int)(w*0.12f), (int)(h*0.08f), RGBA8(0,0,0,255));
    
    // Глаза светятся красным, если видят игрока
    if (e->los) {
        vita2d_draw_rectangle((int)(sx - w*0.2f),  (int)(top + h*0.12f), (int)(w*0.12f), (int)(h*0.08f), RGBA8(255,0,0,255));
        vita2d_draw_rectangle((int)(sx + w*0.08f), (int)(top + h*0.12f), (int)(w*0.12f), (int)(h*0.08f), RGBA8(255,0,0,255));
    }

    float hpw = w * clampf(e->hp / 100.0f, 0, 1);
    vita2d_draw_rectangle((int)(sx - w/2), (int)(top - 6), (int)w, 3, RGBA8(60,60,60,255));
    vita2d_draw_rectangle((int)(sx - w/2), (int)(top - 6), (int)hpw, 3, RGBA8(60,220,60,255));
}

static void drawWeapon(void){
    int cx = SCREEN_W/2;
    int cy = SCREEN_H;

    float bobX = sinf(g_gunBob) * 6.0f;
    float bobY = cosf(g_gunBob * 2.0f) * 4.0f;
    float rx = g_recoil * 6.0f;
    float ry = g_recoil * 12.0f;

    int offsetX = cx + 80 + bobX + rx;
    int offsetY = cy + bobY + ry;

    if (g_reloading) {
        offsetY += 120;
    }

    if (g_weapon == 0) {
        // PISTOL
        vita2d_draw_rectangle(offsetX - 30, offsetY - 160, 40, 100, RGBA8(50,50,55,255));
        vita2d_draw_rectangle(offsetX - 20, offsetY - 180, 20, 20, RGBA8(40,40,45,255));
        vita2d_draw_rectangle(offsetX - 25, offsetY - 60, 30, 80, RGBA8(80,50,30,255));
        vita2d_draw_rectangle(offsetX - 15, offsetY - 30, 20, 40, RGBA8(200,160,130,255));
        if (g_flash > 0) {
            vita2d_draw_rectangle(offsetX - 20, offsetY - 200, 20, 30, RGBA8(255,230,100,255));
            vita2d_draw_rectangle(offsetX - 30, offsetY - 190, 40, 10, RGBA8(255,200,50,255));
        }
    } else if (g_weapon == 1) {
        // AK-47
        vita2d_draw_rectangle(offsetX - 70, offsetY - 40, 60, 70, RGBA8(90,60,30,255));
        vita2d_draw_rectangle(offsetX - 10, offsetY - 120, 60, 60, RGBA8(50,50,55,255));
        vita2d_draw_rectangle(offsetX + 50, offsetY - 140, 40, 30, RGBA8(120,70,30,255));
        vita2d_draw_rectangle(offsetX + 90, offsetY - 130, 50, 15, RGBA8(40,40,40,255));
        vita2d_draw_rectangle(offsetX - 5, offsetY - 60, 25, 60, RGBA8(70,40,20,255));
        vita2d_draw_rectangle(offsetX - 30, offsetY - 60, 20, 60, RGBA8(40,40,40,255));
        vita2d_draw_rectangle(offsetX + 20, offsetY - 80, 30, 40, RGBA8(200,160,130,255));
        if (g_flash > 0) {
            vita2d_draw_rectangle(offsetX + 140, offsetY - 145, 30, 45, RGBA8(255,230,100,255));
            vita2d_draw_rectangle(offsetX + 130, offsetY - 130, 50, 15, RGBA8(255,200,50,255));
        }
    } else {
        // SHOTGUN
        vita2d_draw_rectangle(offsetX - 60, offsetY - 50, 50, 80, RGBA8(60,40,20,255));
        vita2d_draw_rectangle(offsetX - 10, offsetY - 100, 50, 50, RGBA8(50,50,55,255));
        vita2d_draw_rectangle(offsetX + 40, offsetY - 120, 70, 30, RGBA8(80,80,85,255));
        vita2d_draw_rectangle(offsetX + 40, offsetY - 100, 70, 15, RGBA8(60,60,60,255));
        vita2d_draw_rectangle(offsetX - 20, offsetY - 60, 20, 60, RGBA8(60,40,20,255));
        vita2d_draw_rectangle(offsetX + 15, offsetY - 80, 30, 40, RGBA8(200,160,130,255));
        if (g_flash > 0) {
            vita2d_draw_rectangle(offsetX + 110, offsetY - 135, 40, 60, RGBA8(255,230,100,255));
            vita2d_draw_rectangle(offsetX + 100, offsetY - 120, 60, 20, RGBA8(255,200,50,255));
        }
    }
}

static void render(void){
    vita2d_start_drawing();
    vita2d_clear_screen();

    // небо и пол
    vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H/2, RGBA8(38, 55, 82, 255));
    vita2d_draw_rectangle(0, SCREEN_H/2, SCREEN_W, SCREEN_H/2, RGBA8(58, 47, 37, 255));

    // стены (текстурированные)
    for (int x = 0; x < SCREEN_W; x++){
        float rayAng = g_ang - FOV/2.0f + FOV * ((float)x / SCREEN_W);
        int wt, side; float wallX;
        float dist = castRay(rayAng, &wt, &side, &wallX);
        float h = SCREEN_H / dist;
        float top = SCREEN_H/2.0f - h/2.0f;
        vita2d_texture *t = side ? g_texDark[wt-1] : g_tex[wt-1];
        vita2d_draw_texture_part_scale(t, (float)x, top,
                                       wallX * TEX_SIZE, 0, 1, TEX_SIZE,
                                       1.0f, h / TEX_SIZE);
    }

    // враги
    for (int i = 0; i < MAX_ENEMIES; i++){
        if (!g_enemies[i].alive) continue;
        drawEnemy(&g_enemies[i]);
    }

    // 3D оружие
    drawWeapon();

    // прицел
    int cx = SCREEN_W/2, cy = SCREEN_H/2;
    vita2d_draw_rectangle(cx - 12, cy - 1, 24, 2, RGBA8(255,255,255,255));
    vita2d_draw_rectangle(cx - 1, cy - 12, 2, 24, RGBA8(255,255,255,255));

    // миникарта
    int cs = 6;
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++)
            if (g_map[y][x]){
                int t = g_map[y][x] - 1;
                vita2d_draw_rectangle(8 + x*cs, 8 + y*cs, cs-1, cs-1,
                    RGBA8(120 + t*20, 120 - t*15, 120 + ((t*37)%60), 255));
            }
    for (int i = 0; i < MAX_ENEMIES; i++){
        if (!g_enemies[i].alive) continue;
        vita2d_draw_rectangle(8 + (int)g_enemies[i].x*cs - 1, 8 + (int)g_enemies[i].y*cs - 1, 4, 4, RGBA8(255,0,0,255));
    }
    vita2d_draw_rectangle(8 + (int)g_px*cs, 8 + (int)g_py*cs, 4, 4, RGBA8(255,255,0,255));

    // слоты оружия снизу слева
    for (int i = 0; i < 3; i++){
        int bx = 10 + i * 74, by = SCREEN_H - 62;
        if (i == g_weapon) vita2d_draw_rectangle(bx - 2, by - 2, 70, 24, RGBA8(255,255,255,255));
        unsigned col = (i == 0) ? RGBA8(140,140,140,255)
                    : (i == 1) ? RGBA8(70,130,240,255)
                               : RGBA8(230,80,50,255);
        vita2d_draw_rectangle(bx, by, 66, 20, col);
        if (g_font) {
            const char *wname = (i == 0) ? "PST" : (i == 1) ? "AK" : "SG";
            vita2d_pgf_draw_text(g_font, bx + 5, by + 15, RGBA8(0,0,0,255), 1.0f, wname);
        }
    }

    // HP
    vita2d_draw_rectangle(8, SCREEN_H - 34, 204, 16, RGBA8(30,30,30,255));
    int hpw = (int)(200 * clampf(g_hp/100.0f, 0, 1));
    unsigned hpc = (g_hp > 40) ? RGBA8(60,200,70,255) : RGBA8(220,60,50,255);
    vita2d_draw_rectangle(10, SCREEN_H - 32, hpw, 12, hpc);

    if (g_font) {
        char hpStr[32];
        sprintf(hpStr, "HP: %d", (int)g_hp);
        vita2d_pgf_draw_text(g_font, 15, SCREEN_H - 20, RGBA8(255,255,255,255), 1.0f, hpStr);

        // UI Патронов
        char ammoStr[32];
        if (g_reloading) {
            sprintf(ammoStr, "RELOADING...");
        } else {
            sprintf(ammoStr, "%d / INF", g_mag[g_weapon]);
        }
        vita2d_pgf_draw_text(g_font, SCREEN_W - 200, SCREEN_H - 40, RGBA8(255,255,255,255), 1.0f, ammoStr);
        vita2d_pgf_draw_text(g_font, SCREEN_W - 200, SCREEN_H - 70, RGBA8(200,200,200,255), 1.0f, g_weapons[g_weapon].name);
    }

    // индикатор уровней (справа сверху)
    for (int i = 0; i < 3; i++){
        unsigned col = (i <= g_level) ? RGBA8(255, 220, 60, 255) : RGBA8(70,70,70,255);
        vita2d_draw_rectangle(SCREEN_W - 14 - (2 - i) * 20, 10, 14, 14, col);
    }

    // вспышка победы
    if (g_winTimer > 1.45f) vita2d_draw_rectangle(0, 0, SCREEN_W, SCREEN_H, RGBA8(255,255,255,255));

    // красная рамка при уроне
    if (g_hurtFlash > 0){
        for (int i = 0; i < 8; i++){
            vita2d_draw_rectangle(0, i*4, SCREEN_W, 4, RGBA8(180,0,0,255));
            vita2d_draw_rectangle(0, SCREEN_H - (i+1)*4, SCREEN_W, 4, RGBA8(180,0,0,255));
        }
    }

    vita2d_end_drawing();
    vita2d_common_dialog_update();
    vita2d_swap_buffers();
}

int main(void){
    srand((unsigned)sceKernelGetProcessTimeWide());
    vita2d_init();
    vita2d_set_clear_color(RGBA8(0,0,0,255));
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);

    g_font = vita2d_load_default_pgf();

    initTextures();
    loadLevel();

    SceUID th = sceKernelCreateThread("audio", audioThread, 0x10000100, 0x10000, 0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);

    uint64_t last = sceKernelGetProcessTimeWide();
    while (1){
        uint64_t now = sceKernelGetProcessTimeWide();
        float dt = (float)(now - last) / 1000000.0f;
        if (dt > 0.05f) dt = 0.05f;
        last = now;

        update(dt);
        render();
    }
    return 0;
}
