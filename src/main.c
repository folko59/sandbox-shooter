// ============================================================
//  SANDBOX SHOOTER 3D v1.10 — homebrew шутер-песочница для PS Vita
//  Рейкастинг + текстуры + звук + 3 вида оружия + 3 уровня
//
//  Управление:
//    Левый стик      — движение
//    Правый стик     — поворот камеры
//    R               — выстрел
//    L               — поворот влево (доп.)
//    D-Pad <- / ->   — смена оружия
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

#define SCREEN_W    960
#define SCREEN_H    544
#define MAP_W       16
#define MAP_H       16
#define FOV         1.15f
#define TEX_SIZE    64
#define MAX_ENEMIES 8
#define NUM_VOICES  8
#define SAMPLE_RATE 44100

// ---------------- карты уровней ----------------
// 0 — пусто, 1..4 — стены (разные текстуры)
static const int g_maps[3][MAP_H][MAP_W] = {
 { // Уровень 1
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,2,2,0,0,3,0,0,4,0,0,2,2,0,1},
    {1,0,2,0,0,0,3,0,0,4,0,0,0,2,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,0,0,1,1,0,0,0,0,1,1,0,0,0,1},
    {1,0,3,0,1,0,0,0,0,0,0,1,0,3,0,1},
    {1,0,0,0,0,0,0,0,2,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,0,2,2,2,0,0,0,0,0,1},
    {1,0,4,0,1,0,0,0,0,0,0,1,0,4,0,1},
    {1,0,0,0,1,1,0,0,0,0,1,1,0,0,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,0,2,0,0,0,4,0,0,3,0,0,0,2,0,1},
    {1,0,2,2,0,0,4,0,0,3,0,0,2,2,0,1},
    {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
    {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
 },
 { // Уровень 2
    {2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2},
    {2,0,0,0,0,0,0,3,3,0,0,0,0,0,0,2},
    {2,0,1,1,0,4,0,3,0,0,4,0,1,1,0,2},
    {2,0,1,0,0,4,0,0,0,0,4,0,0,1,0,2},
    {2,0,0,0,3,3,0,1,1,0,3,3,0,0,0,2},
    {2,0,4,0,3,0,0,1,0,0,0,3,0,4,0,2},
    {2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2},
    {2,3,3,0,1,1,0,4,0,1,1,0,3,3,0,2},
    {2,0,0,0,0,0,0,4,0,0,0,0,0,0,0,2},
    {2,0,4,0,3,0,0,1,1,0,0,3,0,4,0,2},
    {2,0,0,0,3,3,0,0,0,0,3,3,0,0,0,2},
    {2,0,1,0,0,4,0,0,0,0,4,0,0,1,0,2},
    {2,0,1,1,0,4,0,3,3,0,4,0,1,1,0,2},
    {2,0,0,0,0,0,0,3,0,0,0,0,0,0,0,2},
    {2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2},
    {2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2},
 },
 { // Уровень 3
    {3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3},
    {3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3},
    {3,0,1,0,4,0,2,2,2,2,0,4,0,1,0,3},
    {3,0,0,0,4,0,2,0,0,2,0,4,0,0,0,3},
    {3,0,2,0,0,0,2,0,0,2,0,0,0,2,0,3},
    {3,0,2,0,1,1,0,0,0,0,1,1,0,2,0,3},
    {3,0,0,0,1,0,0,4,4,0,0,1,0,0,0,3},
    {3,0,4,0,0,0,4,0,0,4,0,0,0,4,0,3},
    {3,0,4,0,0,0,4,0,0,4,0,0,0,4,0,3},
    {3,0,0,0,1,0,0,4,4,0,0,1,0,0,0,3},
    {3,0,2,0,1,1,0,0,0,0,1,1,0,2,0,3},
    {3,0,2,0,0,0,2,0,0,2,0,0,0,2,0,3},
    {3,0,0,0,4,0,2,0,0,2,0,4,0,0,0,3},
    {3,0,1,0,4,0,2,2,2,2,0,4,0,1,0,3},
    {3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3},
    {3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3},
 },
};

static int g_map[MAP_H][MAP_W];

typedef struct { float x, y; int hp; int alive; } Enemy;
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
static int   g_loop = 0;            // круги после прохождения всех уровней
static float g_winTimer = 0.0f;

// ---------------- оружие ----------------
typedef struct {
    const char *name;
    float cd;      // перезарядка
    int   dmg;
    int   pellets; // количество дробин
    float spread;  // разброс
    float sndDur;  // длительность звука выстрела
    float sndAmp;
} Weapon;

static const Weapon g_weapons[3] = {
    { "PISTOL",  0.28f, 34, 1, 0.0f,   0.12f, 0.60f },
    { "RIFLE",   0.10f, 12, 1, 0.018f, 0.06f, 0.45f },
    { "SHOTGUN", 0.80f, 20, 6, 0.10f,  0.30f, 0.85f },
};
static const unsigned g_weaponCol[3] = {0,0,0}; // заполняется в init (нужны RGBA8)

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

// freq=0 и noise=1 -> белый шум; sweepTo — конечная частота (0 = без скольжения)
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
static vita2d_texture *g_tex[4];        // обычные
static vita2d_texture *g_texDark[4];    // затенённые (боковые стороны)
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

// type: 0 кирпич, 1 камень, 2 техно-панель, 3 дерево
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
                    if ((x/8 + y/8) % 7 == 0) c = RGBA8(90, 200, 220, 255); // светодиоды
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
            g_map[y][x] = g_maps[g_level][y][x];

    g_px = 1.5f; g_py = 1.5f; g_ang = 0.0f;
    g_hp = 100.0f;
    g_winTimer = 0.0f;
    for (int i = 0; i < MAX_ENEMIES; i++) g_enemies[i].alive = 0;

    int count = 3 + g_level;   // 3 / 4 / 5 врагов
    int placed = 0, guard = 0;
    while (placed < count && guard++ < 500){
        int mx = 1 + rand() % (MAP_W - 2);
        int my = 1 + rand() % (MAP_H - 2);
        if (!cellFreeForSpawn(mx, my)) continue;
        g_enemies[placed].x = mx + 0.5f;
        g_enemies[placed].y = my + 0.5f;
        g_enemies[placed].hp = 100;
        g_enemies[placed].alive = 1;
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

static void shoot(void){
    if (g_shootCd > 0.0f) return;
    const Weapon *w = &g_weapons[g_weapon];
    g_shootCd = w->cd;
    g_flash = (g_weapon == 2) ? 0.12f : 0.07f;
    triggerSound(0.0f, w->sndDur, 1, 0.0f, w->sndAmp);
    if (g_weapon == 2) triggerSound(140.0f, 0.28f, 0, 55.0f, 0.55f); // низкий «бум» дробовика

    int anyHit = 0;
    for (int p = 0; p < w->pellets; p++){
        float a = g_ang;
        if (w->spread > 0) a += ((rand() % 2000) / 1000.0f - 1.0f) * w->spread;
        if (hitscan(a, w->dmg) >= 0) anyHit = 1;
    }
    (void)anyHit;
}

// ---------------- логика ----------------
static void update(float dt){
    sceCtrlPeekBufferPositive(0, &g_pad, 1);

    if (g_pad.buttons & SCE_CTRL_START) sceKernelExitProcess(0);
    if (g_pad.buttons & SCE_CTRL_SELECT) loadLevel();

    if (g_pad.buttons & SCE_CTRL_LEFT){
        if (!(g_pad.buttons & SCE_CTRL_RIGHT)){
            g_weapon = (g_weapon + 2) % 3;
            triggerSound(700.0f, 0.05f, 0, 950.0f, 0.3f);
        }
        while (sceCtrlPeekBufferPositive(0, &g_pad, 1) && (g_pad.buttons & SCE_CTRL_LEFT)) {}
    }
    if (g_pad.buttons & SCE_CTRL_RIGHT){
        g_weapon = (g_weapon + 1) % 3;
        triggerSound(700.0f, 0.05f, 0, 950.0f, 0.3f);
        while (sceCtrlPeekBufferPositive(0, &g_pad, 1) && (g_pad.buttons & SCE_CTRL_RIGHT)) {}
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

    if (g_pad.buttons & SCE_CTRL_RTRIGGER) shoot();
    if (g_pad.buttons & SCE_CTRL_SQUARE)   editWall(0);
    if (g_pad.buttons & SCE_CTRL_TRIANGLE) editWall(1);

    if (g_shootCd > 0)   g_shootCd   -= dt;
    if (g_flash > 0)     g_flash     -= dt;
    if (g_hurtFlash > 0) g_hurtFlash -= dt;

    // враги
    float enemySpd = 1.0f + 0.2f * g_level + 0.15f * g_loop;
    int aliveCount = 0;
    for (int i = 0; i < MAX_ENEMIES; i++){
        if (!g_enemies[i].alive) continue;
        aliveCount++;
        float ex = g_px - g_enemies[i].x, ey = g_py - g_enemies[i].y;
        float dist = sqrtf(ex*ex + ey*ey);
        if (dist > 0.2f){
            float step = enemySpd * dt;
            float mx2 = ex / dist * step, my2 = ey / dist * step;
            if (!isWall((int)(g_enemies[i].x + mx2), (int)g_enemies[i].y)) g_enemies[i].x += mx2;
            if (!isWall((int)g_enemies[i].x, (int)(g_enemies[i].y + my2))) g_enemies[i].y += my2;
        }
        if (dist < 1.1f){
            g_hp -= 22.0f * dt;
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
    float hpw = w * clampf(e->hp / 100.0f, 0, 1);
    vita2d_draw_rectangle((int)(sx - w/2), (int)(top - 6), (int)w, 3, RGBA8(60,60,60,255));
    vita2d_draw_rectangle((int)(sx - w/2), (int)(top - 6), (int)hpw, 3, RGBA8(60,220,60,255));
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

    // пистолет
    vita2d_draw_rectangle(SCREEN_W/2 + 30, SCREEN_H - 120, 70, 120, RGBA8(45,45,50,255));
    vita2d_draw_rectangle(SCREEN_W/2 + 40, SCREEN_H - 140, 30, 40, RGBA8(35,35,40,255));
    if (g_flash > 0)
        vita2d_draw_rectangle(SCREEN_W/2 + 30, SCREEN_H - 180, 80, 45,
                              RGBA8(255, 230 - (g_weapon==2?60:0), 100, 255));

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

    // выбор оружия (3 слота снизу слева)
    for (int i = 0; i < 3; i++){
        int bx = 10 + i * 74, by = SCREEN_H - 62;
        if (i == g_weapon) vita2d_draw_rectangle(bx - 2, by - 2, 70, 24, RGBA8(255,255,255,255));
        unsigned col = (i == 0) ? RGBA8(140,140,140,255)
                    : (i == 1) ? RGBA8(70,130,240,255)
                               : RGBA8(230,80,50,255);
        vita2d_draw_rectangle(bx, by, 66, 20, col);
    }

    // HP
    vita2d_draw_rectangle(8, SCREEN_H - 34, 204, 16, RGBA8(30,30,30,255));
    int hpw = (int)(200 * clampf(g_hp/100.0f, 0, 1));
    unsigned hpc = (g_hp > 40) ? RGBA8(60,200,70,255) : RGBA8(220,60,50,255);
    vita2d_draw_rectangle(10, SCREEN_H - 32, hpw, 12, hpc);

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

    initTextures();
    loadLevel();

    // звуковой поток в отдельном потоке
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
