/* game.h - shared types, constants and globals for ROT SQUAD. */
#ifndef GAME_H
#define GAME_H

#ifdef ARM9
#include <nds.h>
#include <nds/arm9/cache.h>
#include <nds/touch.h>
#include <nds/arm9/sound.h>
#include "gfx.h"
#include "font.h"
#include "sfx.h"
#include "music.h"
#else
#include <stdint.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
#define RGB(r, g, b) ((u16)(0x8000 | ((r) >> 3) | (((g) >> 3) << 5) | (((b) >> 3) << 10)))
#define COL_WHITE 0xFFFF
#endif

/* ------------------------------------------------------------ constants --- */
#define FP        16          /* fixed point: 16 sub-pixels per pixel */
#define WORLD_W   448
#define WORLD_H   336
#define VIEW_W    256
#define VIEW_H    192
#define MAX_Z     48
#define MAX_B     80
#define MAX_PICK  10
#define MAX_FX    72
#define N_SURV    4
#define DOWN_FRAMES  (35 * 60)
#define REVIVE_NEED  80
#define SWING_ANIM   14

enum { S_UP = 0, S_DOWN, S_DEAD };
enum { GS_TITLE = 0, GS_CHARSEL, GS_MAPSEL, GS_PLAY, GS_PAUSE, GS_RESULT };
enum { WS_BREAK = 0, WS_ACTIVE };
enum { W_PISTOL = 0, W_SHOTGUN, W_SMG, W_RIFLE, W_AXE, W_COUNT };
enum { Z_WALKER = 0, Z_RUNNER, Z_BRUTE };
enum { P_MEDKIT = 0, P_AMMO, P_SHOTGUN, P_SMG, P_AXE, P_RIFLE };
enum { MUS_TITLE = 0, MUS_SURVIVE, MUS_HORDE };
enum { O_CAR = 1, O_BARRIER, O_CRATE, O_FENCE, O_HAY, O_BARN, O_TRUCK, O_TROUGH,
       O_KIOSK, O_PLANTER, O_BENCH, O_FOUNTAIN };

/* touch buttons on the bottom screen */
#define PAD_CX   30
#define PAD_CY   172
#define PAD_HALF 15
#define BTN_A_X  208
#define BTN_A_Y  170
#define BTN_A_R  17
#define BTN_B_X  172
#define BTN_B_Y  180
#define BTN_B_R  11
#define BTN_X_X  238
#define BTN_X_Y  156
#define BTN_X_R  10
#define BTN_Y_X  238
#define BTN_Y_Y  184
#define BTN_Y_R  10

typedef struct { const char *name; int mag, dmg, pellets, spread, rate, reload, speed, knock, melee, range; } WeaponDef;
typedef struct { short x, y, w, h; unsigned char kind; } Obst;
typedef struct { u16 bg, fg; const Obst *obst; short px, py; } MapDef;

typedef struct {
	int x, y;              /* world position, 1/16 pixel */
	int hp, maxhp;
	int state;             /* S_UP / S_DOWN / S_DEAD */
	int downTimer, revProg;
	int facex, facey;      /* movement facing, unit 256 */
	int aimx, aimy;        /* aim direction, unit 256 */
	int invuln, flash;
	int weapon;
	unsigned owned;
	int ammo[W_COUNT], spare[W_COUNT];
	int reload, fireCd, swingAnim, swingx, swingy;
	int medkits, healTimer, healCd;
	int anim, rndT;
	int resc;              /* AI: index of downed ally being rescued, or -1 */
	int ord;               /* formation slot for AI followers */
	int wallT, wallDir;    /* wall-slide helper for AI movement */
} Survivor;

typedef struct {
	int active, type;
	int x, y;              /* FP */
	int hp, maxhp, speed, dmg;
	int atkCd, hurt, anim, facex, facey;
	int kx, ky;            /* knockback, FP per frame */
	int spawnT, blockT, sideDir;
} Zombie;

typedef struct { int active, x, y, vx, vy, life, dmg, owner, knock; } Bullet;
typedef struct { int active, kind, x, y, life; } Pickup;
typedef struct { int active, x, y, vx, vy, life, col, size; } Fx;

/* --------------------------------------------------------------- globals --- */
extern u16 fbMain[SCREEN_W * SCREEN_H];
extern u16 fbSub[SCREEN_W * SCREEN_H];
extern u16 bgWorld[WORLD_W * WORLD_H];

extern Survivor surv[N_SURV];
extern Zombie zb[MAX_Z];
extern Bullet bl[MAX_B];
extern Pickup pk[MAX_PICK];
extern Fx fx[MAX_FX];

extern const WeaponDef wdef[W_COUNT];
extern const char *const char_name[N_SURV];
extern const char *const char_role[N_SURV];
extern const char *const char_perk1[N_SURV];
extern const char *const char_perk2[N_SURV];
extern const u16 char_body[N_SURV];
extern const u16 char_trim[N_SURV];
extern const u16 char_hair[N_SURV];
extern const char *const map_name[3];
extern const char *const map_desc[3];
extern const MapDef maps[3];

extern int gameState, selChar, selMap, playerIdx;
extern int frameCount, stageFrames, wave, waveCleared, waveState, breakTimer;
extern int quota, spawned, spawnTimer, spawnInterval, hpMul, spdMul, supplyTimer;
extern int score, kills, shake, overDelay, resultDelay, bannerTimer, bannerTimer2;
extern char bannerLine[40], bannerSub[40];
extern int viewX, viewY, gHeld, gDown;
extern int uiPad, uiA, uiB, uiX, uiY, uiStart;
extern int cdHit, cdGun, cdHurt, cdZdie, cdGroan, cdStep, entSeed;
extern int goArrowT;

/* ---------------------------------------------------------------- helpers --- */
int clamp(int v, int lo, int hi);
int iabs(int v);
int isqrt(int v);
int rnd(int n);
int sin_q(int i);
int cos_q(int i);
void norm256(int *x, int *y);
void rot_vec(int x, int y, int ang, int *ox, int *oy);
void bg_ellipse(int cx, int cy, int rx, int ry, u16 c);
char *put_str2(char **d, const char *t);
void put_num2(char **d, int v, int digits);
void fmt_time(char *dst, int frames);
void set_banner(const char *line, const char *sub, int frames);
void play_sfx(const s8 *data, int len, int vol);
void sfx_lim(const s8 *d, int len, int vol, int *cd, int wait);
void music_play(int track);
void music_stop(void);
void music_mute(int mute);
int char_speed(int ch);
int char_maxhp(int ch);
int char_heal(int ch);
int char_rate(int ch, int rate);

/* ------------------------------------------------------------------ world --- */
void bg_build(int m);
int is_obstacle_px(int px, int py);
int pos_blocked(int px, int py, int r);
int push_out_obstacles(int *x, int *y, int rfp);
int dist2_fp(int ax, int ay, int bx, int by);
int dist_fp(int ax, int ay, int bx, int by);
void spawn_fx(int x, int y, int vx, int vy, int life, u16 col, int size);
int spawn_pickup(int kind, int px, int py);
int find_free_spot(int *px, int *py, int minD, int maxD);
void spawn_random_pickup(void);
void drop_supplies(void);

/* ------------------------------------------------------------------- ents --- */
void start_run(void);
void update_player(void);
void update_ai(int i);
void update_zombies(void);
void separate_zombies(void);
void separate_survivors(void);
void update_bullets(void);
void update_fx(void);
void update_pickups(void);
void update_revive(void);
void update_waves(void);
void tick_timers(void);
int  count_standing(void);
int  count_active_zombies(void);
int  brute_alive(void);
int  player_revive_target(void);
int  nearest_pickup(int x, int y, int rangePx);

/* ----------------------------------------------------------------- render --- */
void render_title(u16 *fb);
void render_charsel(u16 *fb);
void render_mapsel(u16 *fb);
void render_play(u16 *fb);
void render_pause(u16 *fb);
void render_result(u16 *fb);
void draw_sub_title(u16 *fb);
void draw_sub_charsel(u16 *fb);
void draw_sub_mapsel(u16 *fb);
void draw_sub_play(u16 *fb);
void draw_sub_result(u16 *fb);
void draw_survivor_sprite(u16 *fb, int sx, int sy, int ch, int ax, int ay, int anim,
                          int sc, int flash, int weapon, int ring);
void draw_zombie_sprite(u16 *fb, int sx, int sy, int zt, int ax, int ay, int anim,
                        int white, int hurt);
void draw_pickup_icon(u16 *fb, int sx, int sy, int kind, int pulse);

#endif
