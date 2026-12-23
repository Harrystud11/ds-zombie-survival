/* ============================================================================
 *  ROT SQUAD - a top-down 2D zombie survival shooter for Nintendo DS
 *  Original setting, characters, art, music and sound. Written in C with libnds.
 *
 *  Screen 1 (top):    256x192 game view drawn in software.
 *  Screen 2 (bottom): 256x192 HUD with survivor cards and touch controls.
 *  Both buffers live in RAM and are copied to VRAM during VBlank.
 * ========================================================================== */
#include "game.h"

#define FB_BYTES (SCREEN_W * SCREEN_H * 2)

int uiPad, uiA, uiB, uiX, uiY, uiStart;

static int in_circle(int x, int y, int cx, int cy, int r)
{
	int dx = x - cx, dy = y - cy;
	return dx * dx + dy * dy <= r * r;
}

/* Read buttons plus the on-screen touch buttons and fold them together.
 * In the menus a tap anywhere works as A. */
static u32 read_held(void)
{
	static int lastPX, lastPY, lastValid;
	u32 k = keysHeld();
	TouchData tp;
	int px = 0, py = 0, have = 0;

	uiPad = uiA = uiB = uiX = uiY = uiStart = 0;

	if (gameState == GS_TITLE || gameState == GS_CHARSEL || gameState == GS_MAPSEL || gameState == GS_RESULT) {
		if (k & KEY_TOUCH) k |= KEY_A;
		return k;
	}

	if (k & KEY_TOUCH) {
		if (touchRead(&tp)) { lastPX = tp.px; lastPY = tp.py; lastValid = 1; }
		if (lastValid) { px = lastPX; py = lastPY; have = 1; }
	} else {
		lastValid = 0;
		(void)touchRead(&tp);
	}
	if (have) {
		int dx = px - PAD_CX, dy = py - PAD_CY;
		int adx = iabs(dx), ady = iabs(dy);
		if (adx <= PAD_HALF + 8 && ady <= PAD_HALF + 8) {
			if (adx > ady) uiPad = dx < 0 ? 8 : 2;
			else if (ady > adx) uiPad = dy < 0 ? 1 : 4;
		}
		if (in_circle(px, py, BTN_A_X, BTN_A_Y, BTN_A_R + 4)) uiA = 1;
		if (in_circle(px, py, BTN_B_X, BTN_B_Y, BTN_B_R + 4)) uiB = 1;
		if (in_circle(px, py, BTN_X_X, BTN_X_Y, BTN_X_R + 4)) uiX = 1;
		if (in_circle(px, py, BTN_Y_X, BTN_Y_Y, BTN_Y_R + 4)) uiY = 1;
		if (py < 24) uiStart = 1;
	}
	if (uiPad & 1) k |= KEY_UP;
	if (uiPad & 2) k |= KEY_RIGHT;
	if (uiPad & 4) k |= KEY_DOWN;
	if (uiPad & 8) k |= KEY_LEFT;
	if (uiA) k |= KEY_A;
	if (uiB) k |= KEY_B;
	if (uiX) k |= KEY_X;
	if (uiY) k |= KEY_Y;
	if (uiStart) k |= KEY_START;
	return k;
}

int main(void)
{
	int bgM, bgS;
	u16 *vramMain, *vramSub;
	u32 prevHeld = 0;
	int i;

	videoSetMode(MODE_5_2D);
	videoSetModeSub(MODE_5_2D);
	vramSetPrimaryBanks(VRAM_A_MAIN_BG, VRAM_B_MAIN_BG, VRAM_C_SUB_BG, VRAM_D_LCD);

	bgM = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
	bgS = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
	vramMain = (u16 *)bgGetGfxPtr(bgM);
	vramSub = (u16 *)bgGetGfxPtr(bgS);

	soundEnable();

	for (i = 0; i < MAX_Z; i++) zb[i].active = 0;
	for (i = 0; i < MAX_B; i++) bl[i].active = 0;
	for (i = 0; i < MAX_PICK; i++) pk[i].active = 0;
	for (i = 0; i < MAX_FX; i++) fx[i].active = 0;
	gameState = GS_TITLE;
	render_title(fbMain);
	draw_sub_title(fbSub);

	for (;;) {
		u32 held, down;

		DC_FlushRange(fbMain, FB_BYTES);
		DC_FlushRange(fbSub, FB_BYTES);
		swiWaitForVBlank();
		dmaCopy(fbMain, vramMain, FB_BYTES);
		dmaCopy(fbSub, vramSub, FB_BYTES);

		scanKeys();
		held = read_held();
		down = held & ~prevHeld;
		prevHeld = held;
		gHeld = (int)held;
		gDown = (int)down;
		frameCount++;
		tick_timers();

		switch (gameState) {
		case GS_TITLE:
			music_play(MUS_TITLE);
			render_title(fbMain);
			draw_sub_title(fbSub);
			if (down & (KEY_START | KEY_A)) {
				play_sfx(sfx_start, sfx_start_len, 100);
				gameState = GS_CHARSEL;
			}
			break;

		case GS_CHARSEL:
			music_play(MUS_TITLE);
			if (down & (KEY_LEFT | KEY_UP)) {
				selChar = (selChar + N_SURV - 1) % N_SURV;
				play_sfx(sfx_click, sfx_click_len, 70);
			}
			if (down & (KEY_RIGHT | KEY_DOWN)) {
				selChar = (selChar + 1) % N_SURV;
				play_sfx(sfx_click, sfx_click_len, 70);
			}
			if (down & KEY_B) {
				play_sfx(sfx_click, sfx_click_len, 70);
				gameState = GS_TITLE;
			} else if (down & (KEY_A | KEY_START)) {
				play_sfx(sfx_start, sfx_start_len, 100);
				gameState = GS_MAPSEL;
			}
			if (gameState == GS_CHARSEL) { render_charsel(fbMain); draw_sub_charsel(fbSub); }
			break;

		case GS_MAPSEL:
			music_play(MUS_TITLE);
			if (down & (KEY_LEFT | KEY_UP)) {
				selMap = (selMap + 2) % 3;
				play_sfx(sfx_click, sfx_click_len, 70);
			}
			if (down & (KEY_RIGHT | KEY_DOWN)) {
				selMap = (selMap + 1) % 3;
				play_sfx(sfx_click, sfx_click_len, 70);
			}
			if (down & KEY_B) {
				play_sfx(sfx_click, sfx_click_len, 70);
				gameState = GS_CHARSEL;
			} else if (down & (KEY_A | KEY_START)) {
				play_sfx(sfx_start, sfx_start_len, 100);
				start_run();
				gameState = GS_PLAY;
			}
			if (gameState == GS_MAPSEL) { render_mapsel(fbMain); draw_sub_mapsel(fbSub); }
			break;

		case GS_PLAY:
			if (down & KEY_START) {
				play_sfx(sfx_click, sfx_click_len, 70);
				gameState = GS_PAUSE;
				music_mute(1);
				render_pause(fbMain);
				draw_sub_play(fbSub);
				break;
			}
			if (overDelay > 0) {
				overDelay++;
				if (overDelay >= 70) {
					gameState = GS_RESULT;
					resultDelay = 0;
					music_stop();
					play_sfx(sfx_over, sfx_over_len, 100);
				}
			} else {
				stageFrames++;
				update_player();
				for (i = 0; i < N_SURV; i++)
					if (i != playerIdx) update_ai(i);
				update_zombies();
				separate_zombies();
				separate_survivors();
				update_bullets();
				update_revive();
				update_fx();
				update_pickups();
				update_waves();
				if (count_standing() == 0) {
					overDelay = 1;
					shake = 10;
				}
			}
			if (gameState == GS_PLAY) {
				music_play((brute_alive() > 0 && wave >= 4) ? MUS_HORDE : MUS_SURVIVE);
				render_play(fbMain);
				draw_sub_play(fbSub);
			}
			break;

		case GS_PAUSE:
			if (down & KEY_START) {
				gameState = GS_PLAY;
				music_mute(0);
			} else if (down & KEY_B) {
				play_sfx(sfx_click, sfx_click_len, 70);
				gameState = GS_TITLE;
				music_mute(0);
				music_stop();
			}
			if (gameState == GS_PAUSE) {
				render_pause(fbMain);
				draw_sub_play(fbSub);
			}
			break;

		case GS_RESULT:
			resultDelay++;
			if (resultDelay > 20) {
				if (down & KEY_A) {
					play_sfx(sfx_start, sfx_start_len, 100);
					start_run();
					gameState = GS_PLAY;
				} else if (down & KEY_B) {
					play_sfx(sfx_click, sfx_click_len, 70);
					gameState = GS_MAPSEL;
				} else if (down & KEY_START) {
					play_sfx(sfx_click, sfx_click_len, 70);
					gameState = GS_TITLE;
				}
			}
			if (gameState == GS_RESULT) { render_result(fbMain); draw_sub_result(fbSub); }
			break;
		}
	}
	return 0;
}
