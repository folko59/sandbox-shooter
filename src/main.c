// ============================================================
//  SANDBOX SHOOTER TRUE 3D v3.11 — Fixed UI Rendering
// ============================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/audioout.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
// Заглушки для отсутствующей библиотеки SceShaccCgExt_stub
int sceShaccCgExtEnableExtensions(void) { return 0; }
int sceShaccCgExtDisableExtensions(void) { return 0; }
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#define SCREEN_W    960
#define SCREEN_H    544
#define MAP_W       24
#define MAP_H       24
#define MAX_ENEMIES 10
#define NUM_VOICES  16
#define SAMPLE_RATE 44100

// ---------------- карты уровней (24x24) ----------------
static const char *g_maps[3][MAP_H] = {
 { "111111111111111111111111","100000000000000000000001","102200000000000000000201","102000000000000000000201","100000000000000000000001","100000001111000011110001","100000001000000000010001","100333001000000000010001","100300001000000000010001","100300000000000000000001","100000000000000000000001","100000001111000011110001","100000001000000000010001","100000000000000000000001","100000000000000000000001","100444001000000000010001","100400001000000000010001","100400001111000011110001","100000000000000000000001","100000000000000000000001","100000000000000000000001","102200000000000000000201","102000000000000000000201","111111111111111111111111" },
 { "222222222222222222222222","200000000000000000000002","200111000000000000011102","200100000000000000000102","200100000000000000000102","200000000000000000000002","200000000000000000000002","200333000000000000033302","200300000000000000000302","200300000000000000000302","200000000000000000000002","200000000000000000000002","200444000000000000044402","200400000000000000000402","200400000000000000000402","200000000000000000000002","200000000000000000000002","200111000000000000011102","200100000000000000000102","200100000000000000000102","200000000000000000000002","200000000000000000000002","200000000000000000000002","222222222222222222222222" },
 { "333333333333333333333333","300000000000000000000003","300000000000000000000003","300011000000000000110003","300010000000000000010003","300010000000000000010003","300000000000000000000003","300000000000000000000003","300022000000000000220003","300020000000000000020003","300020000000000000020003","300000000000000000000003","300000000000000000000003","300044000000000000440003","300040000000000000040003","300040000000000000040003","300000000000000000000003","300000000000000000000003","300011000000000000110003","300010000000000000010003","300010000000000000010003","300000000000000000000003","300000000000000000000003","333333333333333333333333" }
};

static int g_map[MAP_H][MAP_W];

typedef struct { 
    float x, y; 
    int hp; 
    int alive; 
    float attackCd;
    int los; 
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

static int   g_mag[3] = { 12, 30, 8 };
static int   g_reloading = 0;
static float g_reloadTimer = 0.0f;
static float g_recoil = 0.0f; 
static float g_gunBob = 0.0f; 
static int   g_prevButtons = 0;

typedef struct {
    const char *name; float cd; int dmg; int autoFire; int pellets; int magSize; float reloadTime; float sndDur; float sndAmp; float recoilAmt;
} Weapon;

static const Weapon g_weapons[3] = {
    { "PISTOL",  0.25f, 35, 0, 1, 12, 1.2f, 0.08f, 0.6f, 4.0f },
    { "AK-47",   0.09f, 22, 1, 1, 30, 2.0f, 0.06f, 0.5f, 2.0f },
    { "SHOTGUN", 0.80f, 20, 0, 6, 8,  2.5f, 0.20f, 0.8f, 10.0f }
};

static SceCtrlData g_pad;

// ---------------- звук ----------------
typedef struct {
    volatile int active; volatile float amp, decay, freq, freqDelta, phase; volatile int noise; volatile unsigned rng;
} Voice;
static Voice g_voices[NUM_VOICES];
static volatile int g_audioRunning = 1;

static void triggerSound(float freq, float dur, int noise, float sweepTo, float amp){
    for (int i = 0; i < NUM_VOICES; i++){
        Voice *v = &g_voices[i];
        if (v->active) continue;
        v->active = 0; v->amp = amp; v->decay = powf(0.001f, 1.0f / (dur * SAMPLE_RATE));
        v->freq = freq; v->freqDelta = (sweepTo > 0) ? (sweepTo - freq) / dur : 0.0f;
        v->phase = 0.0f; v->noise = noise; v->rng = 12345u + (unsigned)(freq * 7.0f); v->active = 1;
        return;
    }
}

static int audioThread(SceSize argc, void *argv){
    (void)argc; (void)argv;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, 1024, SAMPLE_RATE, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) return sceKernelExitDeleteThread(0);
    static int16_t buf[1024 * 2];
    while (g_audioRunning){
        for (int i = 0; i < 1024; i++){
            float s = 0.0f;
            for (int v = 0; v < NUM_VOICES; v++){
                Voice *vo = &g_voices[v];
                if (!vo->active) continue;
                float smp;
                if (vo->noise){ vo->rng = vo->rng * 1664525u + 1013904223u; smp = ((float)(vo->rng >> 16) / 32768.0f - 1.0f); }
                else { vo->phase += vo->freq * 2.0f * (float)M_PI / SAMPLE_RATE; if (vo->phase > 2.0f * (float)M_PI) vo->phase -= 2.0f * (float)M_PI; smp = sinf(vo->phase); }
                s += smp * vo->amp; vo->freq += vo->freqDelta / SAMPLE_RATE; vo->amp *= vo->decay; if (vo->amp < 0.001f) vo->active = 0;
            }
            s *= 0.5f; if (s > 1.0f) s = 1.0f; if (s < -1.0f) s = -1.0f;
            int16_t out = (int16_t)(s * 12000); buf[i*2] = out; buf[i*2+1] = out;
        }
        sceAudioOutOutput(port, buf);
    }
    return sceKernelExitDeleteThread(0);
}

// ---------------- 3D Модели и OBJ Парсер ----------------
#define MAX_VERTS 5000
#define MAX_FACES 5000
typedef struct { float v[MAX_VERTS][3]; int f[MAX_FACES][3]; int num_v, num_f; } Model3D;
Model3D g_gunModel;

void loadOBJ(const char *filename, Model3D *model) {
    FILE *file = fopen(filename, "r");
    if (!file) return;
    char line[256];
    model->num_v = 0; model->num_f = 0;
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == 'v' && line[1] == ' ') {
            if (model->num_v < MAX_VERTS) {
                sscanf(line, "v %f %f %f", &model->v[model->num_v][0], &model->v[model->num_v][1], &model->v[model->num_v][2]);
                model->num_v++;
            }
        } else if (line[0] == 'f' && line[1] == ' ') {
            if (model->num_f < MAX_FACES) {
                int v1, v2, v3;
                if (sscanf(line, "f %d/%*d/%*d %d/%*d/%*d %d/%*d/%*d", &v1, &v2, &v3) == 3 ||
                    sscanf(line, "f %d//%*d %d//%*d %d//%*d", &v1, &v2, &v3) == 3 ||
                    sscanf(line, "f %d %d %d", &v1, &v2, &v3) == 3) {
                    model->f[model->num_f][0] = v1 - 1; model->f[model->num_f][1] = v2 - 1; model->f[model->num_f][2] = v3 - 1;
                    model->num_f++;
                }
            }
        }
    }
    fclose(file);
}

void drawBox(float x, float y, float z, float w, float h, float d, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_QUADS);
    glVertex3f(x-w, y-h, z+d); glVertex3f(x+w, y-h, z+d); glVertex3f(x+w, y+h, z+d); glVertex3f(x-w, y+h, z+d);
    glVertex3f(x-w, y-h, z-d); glVertex3f(x-w, y+h, z-d); glVertex3f(x+w, y+h, z-d); glVertex3f(x+w, y-h, z-d);
    glVertex3f(x-w, y+h, z-d); glVertex3f(x-w, y+h, z+d); glVertex3f(x+w, y+h, z+d); glVertex3f(x+w, y+h, z-d);
    glVertex3f(x-w, y-h, z-d); glVertex3f(x+w, y-h, z-d); glVertex3f(x+w, y-h, z+d); glVertex3f(x-w, y-h, z+d);
    glVertex3f(x-w, y-h, z-d); glVertex3f(x-w, y-h, z+d); glVertex3f(x-w, y+h, z+d); glVertex3f(x-w, y+h, z-d);
    glVertex3f(x+w, y-h, z-d); glVertex3f(x+w, y+h, z-d); glVertex3f(x+w, y+h, z+d); glVertex3f(x+w, y-h, z+d);
    glEnd();
}

void drawProceduralAK47() {
    drawBox(0.0f, 0.02f, -0.5f, 0.015f, 0.015f, 0.2f, 0.1f, 0.1f, 0.1f); // Ствол
    drawBox(0.0f, 0.0f, 0.0f, 0.05f, 0.06f, 0.3f, 0.2f, 0.2f, 0.25f);    // Основа
    drawBox(0.0f, 0.0f, -0.25f, 0.06f, 0.05f, 0.15f, 0.6f, 0.3f, 0.1f);  // Дерево
    drawBox(0.0f, -0.05f, 0.35f, 0.04f, 0.05f, 0.2f, 0.6f, 0.3f, 0.1f);  // Приклад
    
    glPushMatrix();
    glTranslatef(0.0f, -0.1f, 0.1f);
    glRotatef(-20, 1, 0, 0);
    drawBox(0.0f, 0.0f, 0.0f, 0.03f, 0.08f, 0.03f, 0.6f, 0.3f, 0.1f); // Рукоять
    glPopMatrix();
    
    glPushMatrix();
    glTranslatef(0.0f, -0.15f, -0.05f);
    glRotatef(15, 1, 0, 0);
    drawBox(0.0f, 0.0f, 0.0f, 0.03f, 0.1f, 0.05f, 0.15f, 0.15f, 0.15f); // Магазин
    glPopMatrix();
}

// ---------------- Рендер Мира ----------------
static void drawWalls() {
    glBegin(GL_QUADS);
    for (int y = 0; y < MAP_H; y++) {
        for (int x = 0; x < MAP_W; x++) {
            if (g_map[y][x] != 0) {
                int type = g_map[y][x];
                if (type == 1) glColor3f(0.7f, 0.3f, 0.2f);
                else if (type == 2) glColor3f(0.5f, 0.5f, 0.5f);
                else if (type == 3) glColor3f(0.2f, 0.4f, 0.6f);
                else glColor3f(0.5f, 0.35f, 0.1f);
                float h = 1.0f;
                if (y > 0 && g_map[y-1][x] == 0) { glVertex3f(x, 0, y); glVertex3f(x+1, 0, y); glVertex3f(x+1, h, y); glVertex3f(x, h, y); }
                if (y < MAP_H-1 && g_map[y+1][x] == 0) { glVertex3f(x, 0, y+1); glVertex3f(x+1, 0, y+1); glVertex3f(x+1, h, y+1); glVertex3f(x, h, y+1); }
                if (x > 0 && g_map[y][x-1] == 0) { glVertex3f(x, 0, y); glVertex3f(x, 0, y+1); glVertex3f(x, h, y+1); glVertex3f(x, h, y); }
                if (x < MAP_W-1 && g_map[y][x+1] == 0) { glVertex3f(x+1, 0, y); glVertex3f(x+1, 0, y+1); glVertex3f(x+1, h, y+1); glVertex3f(x+1, h, y); }
            }
        }
    }
    glEnd();
}

// ---------------- Логика ----------------
static int isWall(int mx, int my){
    if (mx < 0 || my < 0 || mx >= MAP_W || my >= MAP_H) return 1;
    return g_map[my][mx] != 0;
}

static float castRayLOS(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float dist = sqrtf(dx*dx + dy*dy);
    int steps = (int)(dist * 4.0f);
    for (int i = 1; i < steps; i++) {
        float t = (float)i / steps;
        if (isWall((int)(x1 + dx*t), (int)(y1 + dy*t))) return 0.0f;
    }
    return 1.0f;
}

static void loadLevel(void){
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++)
            g_map[y][x] = g_maps[g_level][y][x] - '0';
    g_px = 1.5f; g_py = 1.5f; g_ang = 0.0f; g_hp = 100.0f; g_winTimer = 0.0f; g_reloading = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) g_enemies[i].alive = 0;
    int count = 4 + g_level * 2 + g_loop * 2; if (count > MAX_ENEMIES) count = MAX_ENEMIES;
    int placed = 0, guard = 0;
    while (placed < count && guard++ < 500){
        int mx = 1 + rand() % (MAP_W - 2), my = 1 + rand() % (MAP_H - 2);
        if (isWall(mx, my) || (mx==(int)g_px && my==(int)g_py)) continue;
        g_enemies[placed].x = mx + 0.5f; g_enemies[placed].y = my + 0.5f;
        g_enemies[placed].hp = 100; g_enemies[placed].alive = 1;
        g_enemies[placed].attackCd = 1.0f + (rand()%100)/100.0f;
        g_enemies[placed].strafeTimer = 0; g_enemies[placed].los = 0;
        placed++;
    }
}

static void shoot(void){
    if (g_shootCd > 0.0f || g_reloading) return;
    const Weapon *w = &g_weapons[g_weapon];
    if (g_mag[g_weapon] <= 0) { triggerSound(1200.0f, 0.05f, 0, 0.0f, 0.3f); g_reloading = 1; g_reloadTimer = w->reloadTime; return; }
    g_mag[g_weapon]--; g_shootCd = w->cd; g_flash = 0.08f; g_recoil = w->recoilAmt;
    triggerSound(0.0f, w->sndDur, 1, 0.0f, w->sndAmp);

    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].alive) continue;
        float ex = g_enemies[i].x - g_px, ey = g_enemies[i].y - g_py;
        float dist = sqrtf(ex*ex + ey*ey);
        float diff = fabsf(atan2f(ey, ex) - g_ang);
        while (diff > M_PI) diff = fabsf(diff - 2*M_PI);
        
        if (dist < 15.0f && diff < 0.2f && castRayLOS(g_px, g_py, g_enemies[i].x, g_enemies[i].y)) {
            g_enemies[i].hp -= w->dmg;
            if (g_enemies[i].hp <= 0) { g_enemies[i].alive = 0; triggerSound(500.0f, 0.35f, 0, 80.0f, 0.5f); }
            else triggerSound(880.0f, 0.07f, 0, 0.0f, 0.4f);
            break;
        }
    }
    if (g_mag[g_weapon] <= 0) { g_reloading = 1; g_reloadTimer = w->reloadTime; }
}

static void update(float dt){
    sceCtrlPeekBufferPositive(0, &g_pad, 1);
    if (g_pad.buttons & SCE_CTRL_START) sceKernelExitProcess(0);
    if (g_pad.buttons & SCE_CTRL_SELECT) loadLevel();

    if ((g_pad.buttons & SCE_CTRL_LEFT) && !(g_prevButtons & SCE_CTRL_LEFT)) { g_weapon = (g_weapon + 2) % 3; g_reloading = 0; }
    if ((g_pad.buttons & SCE_CTRL_RIGHT) && !(g_prevButtons & SCE_CTRL_RIGHT)) { g_weapon = (g_weapon + 1) % 3; g_reloading = 0; }
    if ((g_pad.buttons & SCE_CTRL_DOWN) && !(g_prevButtons & SCE_CTRL_DOWN)) { if (!g_reloading && g_mag[g_weapon] < g_weapons[g_weapon].magSize) { g_reloading = 1; g_reloadTimer = g_weapons[g_weapon].reloadTime; } }

    float rot = ((int)g_pad.rx - 128) / 128.0f;
    g_ang += rot * 2.4f * dt;

    float fwd = -((int)g_pad.ly - 128) / 128.0f;
    float str =  ((int)g_pad.lx - 128) / 128.0f;
    if (fabsf(fwd) < 0.15f) fwd = 0; if (fabsf(str) < 0.15f) str = 0;
    if (fwd || str) g_gunBob += dt * 15.0f; else g_gunBob += dt * 2.0f;

    float spd = 3.0f * dt;
    if (g_dashT > 0) { g_dashT -= dt; spd = 9.0f * dt; fwd = 1.0f; str = 0; }
    if (g_dashCd > 0) g_dashCd -= dt;

    float dx = (cosf(g_ang) * fwd - sinf(g_ang) * str) * spd;
    float dy = (sinf(g_ang) * fwd + cosf(g_ang) * str) * spd;
    if (!isWall((int)(g_px + dx), (int)g_py)) g_px += dx;
    if (!isWall((int)g_px, (int)(g_py + dy))) g_py += dy;

    if ((g_pad.buttons & SCE_CTRL_CIRCLE) && g_dashCd <= 0 && g_dashT <= 0) { g_dashT = 0.18f; g_dashCd = 1.2f; triggerSound(300.0f, 0.18f, 0, 760.0f, 0.35f); }
    if (g_weapons[g_weapon].autoFire) { if (g_pad.buttons & SCE_CTRL_RTRIGGER) shoot(); }
    else if ((g_pad.buttons & SCE_CTRL_RTRIGGER) && !(g_prevButtons & SCE_CTRL_RTRIGGER)) shoot();

    if (g_shootCd > 0) g_shootCd -= dt;
    if (g_flash > 0) g_flash -= dt;
    if (g_hurtFlash > 0) g_hurtFlash -= dt;
    if (g_recoil > 0) g_recoil -= dt * 20.0f;

    if (g_reloading) {
        g_reloadTimer -= dt;
        if (g_reloadTimer <= 0) { g_reloading = 0; g_mag[g_weapon] = g_weapons[g_weapon].magSize; triggerSound(1200.0f, 0.05f, 0, 1000.0f, 0.4f); }
    }

    float enemySpd = 1.2f + 0.15f * g_level;
    int aliveCount = 0;
    for (int i = 0; i < MAX_ENEMIES; i++){
        if (!g_enemies[i].alive) continue;
        aliveCount++;
        Enemy *e = &g_enemies[i];
        float ex = g_px - e->x, ey = g_py - e->y;
        float dist = sqrtf(ex*ex + ey*ey);
        e->los = (dist < 12.0f && castRayLOS(e->x, e->y, g_px, g_py));

        if (e->los) {
            e->attackCd -= dt;
            if (e->attackCd <= 0) { e->attackCd = 1.5f; g_hp -= 12.0f; g_hurtFlash = 0.2f; triggerSound(0.0f, 0.1f, 1, 0.0f, 0.4f); }
            e->strafeTimer -= dt;
            if (e->strafeTimer <= 0) { e->strafeTimer = 1.0f; e->strafeDir = (rand()%2 == 0) ? 1.0f : -1.0f; }
            float mx2 = cosf(atan2f(ey, ex) + (M_PI/2.0f)*e->strafeDir) * enemySpd * dt;
            float my2 = sinf(atan2f(ey, ex) + (M_PI/2.0f)*e->strafeDir) * enemySpd * dt;
            if (!isWall((int)(e->x + mx2), (int)e->y)) e->x += mx2;
            if (!isWall((int)e->x, (int)(e->y + my2))) e->y += my2;
        } else {
            float mx2 = (ex / dist) * enemySpd * dt;
            float my2 = (ey / dist) * enemySpd * dt;
            if (!isWall((int)(e->x + mx2), (int)e->y)) e->x += mx2;
            if (!isWall((int)e->x, (int)(e->y + my2))) e->y += my2;
        }
        if (dist < 1.0f && e->los) { g_hp -= 15.0f * dt; g_hurtFlash = 0.15f; }
    }

    if (aliveCount == 0 && g_winTimer <= 0.0f && g_hp > 0) { g_winTimer = 1.6f; triggerSound(400.0f, 0.45f, 0, 1500.0f, 0.5f); }
    if (g_winTimer > 0.0f) { g_winTimer -= dt; if (g_winTimer <= 0.0f) { g_level++; if (g_level > 2){ g_level = 0; g_loop++; } loadLevel(); } }
    if (g_hp <= 0.0f) { loadLevel(); }

    g_prevButtons = g_pad.buttons;
}

// ---------------- Главный Рендер (OpenGL 3D) ----------------
static void render3D(void) {
    glClearColor(0.15f, 0.2f, 0.3f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-1.0f, 1.0f, -0.5f, 0.5f, 0.5f, 100.0f);
    
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(g_ang * 180.0f / M_PI + 90.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(-g_px, -0.5f, -g_py);

    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0);
    GLfloat light_pos[] = { 0.5f, 1.0f, 0.5f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, light_pos);

    drawWalls();

    glDisable(GL_LIGHTING);
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!g_enemies[i].alive) continue;
        glPushMatrix();
        glTranslatef(g_enemies[i].x, 0.3f, g_enemies[i].y);
        if (g_enemies[i].los) glColor3f(1.0f, 0.0f, 0.0f); else glColor3f(0.5f, 0.1f, 0.1f);
        glBegin(GL_QUADS);
        glVertex3f(-0.3f, -0.3f, 0.0f); glVertex3f(0.3f, -0.3f, 0.0f);
        glVertex3f(0.3f,  0.3f, 0.0f); glVertex3f(-0.3f,  0.3f, 0.0f);
        glEnd();
        glPopMatrix();
    }

    // Оружие
    glClear(GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-1.0f, 1.0f, -0.5f, 0.5f, 0.1f, 10.0f);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    float bobX = sinf(g_gunBob) * 0.05f;
    float bobY = cosf(g_gunBob * 2.0f) * 0.05f;
    float rY = g_recoil * 0.1f;
    if (g_reloading) bobY -= 0.5f;

    glTranslatef(0.4f + bobX, -0.4f + bobY + rY, -1.0f);
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);

    glEnable(GL_LIGHTING);
    if (g_gunModel.num_f > 0) {
        glBegin(GL_TRIANGLES);
        for (int i = 0; i < g_gunModel.num_f; i++) {
            float *v1 = g_gunModel.v[g_gunModel.f[i][0]];
            float *v2 = g_gunModel.v[g_gunModel.f[i][1]];
            float *v3 = g_gunModel.v[g_gunModel.f[i][2]];
            float nx = (v2[1]-v1[1])*(v3[2]-v1[2]) - (v2[2]-v1[2])*(v3[1]-v1[1]);
            float ny = (v2[2]-v1[2])*(v3[0]-v1[0]) - (v2[0]-v1[0])*(v3[2]-v1[2]);
            float nz = (v2[0]-v1[0])*(v3[1]-v1[1]) - (v2[1]-v1[1])*(v3[0]-v1[0]);
            float len = sqrtf(nx*nx + ny*ny + nz*nz); if (len>0){ nx/=len; ny/=len; nz/=len; }
            glNormal3f(nx, ny, nz);
            glVertex3fv(v1); glVertex3fv(v2); glVertex3fv(v3);
        }
        glEnd();
    } else {
        if (g_weapon == 1) drawProceduralAK47();
        else if (g_weapon == 0) drawBox(0.0f, 0.0f, 0.0f, 0.03f, 0.08f, 0.1f, 0.2f, 0.2f, 0.2f);
        else drawBox(0.0f, 0.0f, 0.0f, 0.04f, 0.04f, 0.25f, 0.3f, 0.15f, 0.05f);
    }

    if (g_flash > 0) {
        glDisable(GL_LIGHTING);
        glColor3f(1.0f, 0.9f, 0.2f);
        glTranslatef(0.0f, 0.05f, -0.8f);
        glBegin(GL_QUADS);
        glVertex3f(-0.1f, -0.1f, 0.0f); glVertex3f(0.1f, -0.1f, 0.0f);
        glVertex3f(0.1f,  0.1f, 0.0f); glVertex3f(-0.1f,  0.1f, 0.0f);
        glEnd();
    }
}

// ---------------- 2D UI (Прицел и Урон) ----------------
static void drawUI(void) {
    // Переключаем матрицы в 2D режим (Ортографическая проекция)
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    
    // Отключаем 3D-эффекты для интерфейса
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);

    // Прицел
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(SCREEN_W/2 - 12, SCREEN_H/2 - 1); glVertex2f(SCREEN_W/2 + 12, SCREEN_H/2 - 1);
    glVertex2f(SCREEN_W/2 + 12, SCREEN_H/2 + 1); glVertex2f(SCREEN_W/2 - 12, SCREEN_H/2 + 1);
    glVertex2f(SCREEN_W/2 - 1, SCREEN_H/2 - 12); glVertex2f(SCREEN_W/2 + 1, SCREEN_H/2 - 12);
    glVertex2f(SCREEN_W/2 + 1, SCREEN_H/2 + 12); glVertex2f(SCREEN_W/2 - 1, SCREEN_H/2 + 12);
    glEnd();

    // Красная рамка урона
    if (g_hurtFlash > 0) {
        glColor4f(1.0f, 0.0f, 0.0f, g_hurtFlash * 3.0f);
        glBegin(GL_QUADS);
        glVertex2f(0, 0); glVertex2f(SCREEN_W, 0);
        glVertex2f(SCREEN_W, SCREEN_H); glVertex2f(0, SCREEN_H);
        glEnd();
    }
}

int main(void){
    srand((unsigned)sceKernelGetProcessTimeWide());
    vglInit(0x800000);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);

    loadOBJ("ux0:data/ak47.obj", &g_gunModel);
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
        
        render3D();     // 1. Рисуем 3D мир и оружие
        drawUI();       // 2. Рисуем 2D прицел поверх
        
        vglSwapBuffers(GL_FALSE); // 3. Показываем готовый кадр (только ОДИН раз в конце!)
    }
    return 0;
}
