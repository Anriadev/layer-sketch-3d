// Mis dibujos: todos los dibujos guardados en la SD, con miniatura y vista 3D.
// Se incluye desde main.c después de gallery.inc (usa sus texturas y celdas).

#include <dirent.h>

#define MINE_MAX 500
static bool inMine = false;
static int mIds[MINE_MAX], mCount = 0, mPage = 0, mSel = 0;
static bool mConfirmDel = false;
static u8 mThumbState[G_PER_PAGE];       // 0 pendiente, 2 lista, 3 sin miniatura
static int mViewId = -1;

static int idDesc(const void* a, const void* b) { return *(const int*)b - *(const int*)a; }

static void mineScan(void) {
	mCount = 0;
	DIR* d = opendir(MINE_DIR);
	if (d) {
		struct dirent* e;
		while ((e = readdir(d)) && mCount < MINE_MAX) {
			size_t l = strlen(e->d_name);
			if (l < 5 || strcmp(e->d_name + l - 4, ".d3d")) continue;
			int id = atoi(e->d_name);
			if (id > 0) mIds[mCount++] = id;
		}
		closedir(d);
	}
	qsort(mIds, mCount, sizeof(int), idDesc);   // los más nuevos primero
	memset(mThumbState, 0, sizeof(mThumbState));
	mViewId = -1;
}

static int mPages(void) { return mCount ? (mCount + G_PER_PAGE - 1) / G_PER_PAGE : 1; }
static int mOnPage(void) { int n = mCount - mPage * G_PER_PAGE; return n < 0 ? 0 : n > G_PER_PAGE ? G_PER_PAGE : n; }
static int mSelId(void) { int i = mPage * G_PER_PAGE + mSel; return (mSel < mOnPage() && i < mCount) ? mIds[i] : 0; }

static void mSelectId(int id) {
	for (int i = 0; i < mCount; i++)
		if (mIds[i] == id) { mPage = i / G_PER_PAGE; mSel = i % G_PER_PAGE; return; }
	mPage = 0;
	mSel = 0;
}

static void openMine(void) {
	saveIfNeeded();                       // que el dibujo actual aparezca con su miniatura al día
	if (!galleryAllocTex()) { errorToast(T(S_GALLERY_MEM)); return; }
	mineScan();
	mSelectId(curId);
	mConfirmDel = false;
	inMine = true;
	overlay = OV_NONE;
	play(SND_OPEN);
}

static void closeMine(void) {
	inMine = false;
	galleryFreeTex();
	play(SND_CLOSE);
}

// Carga una cosa por fotograma: la vista 3D de la selección o una miniatura
static void minePump(void) {
	if (!inMine) return;
	int id = mSelId();
	char p[64];
	if (id && id != mViewId) {
		mViewId = id;
		gViewN = 0;
		minePath(p, sizeof(p), id, "d3d");
		FILE* f = fopen(p, "rb");
		if (!f) return;
		fseek(f, 0, SEEK_END);
		long n = ftell(f);
		fseek(f, 0, SEEK_SET);
		u8* raw = n > 8 && n <= 8 + MAX_LAYERS * (4 + LAYER_BYTES) ? malloc(n) : NULL;
		if (raw && fread(raw, 1, n, f) == (size_t)n) loadView(id, raw, n);
		free(raw);
		fclose(f);
		return;
	}
	u8 buf[THUMB_W * THUMB_H * 4];
	for (int i = 0; i < mOnPage(); i++) {
		if (mThumbState[i]) continue;
		mThumbState[i] = 3;
		minePath(p, sizeof(p), mIds[mPage * G_PER_PAGE + i], "thm");
		FILE* f = fopen(p, "rb");
		if (!f) return;
		if (fread(buf, 1, sizeof(buf), f) == sizeof(buf)) { loadThumb(i, buf); mThumbState[i] = 2; }
		fclose(f);
		return;
	}
}

// ---------------------------------------------------------------- acciones
static void mOpen(void) {
	int id = mSelId();
	if (!id) { play(SND_ERROR); return; }
	if (id != curId) {
		saveIfNeeded();
		if (!loadDrawingId(id)) { errorToast(T(S_CANT_LOAD)); return; }
		showToast(T(S_OPENED));
	}
	closeMine();
}

static void mNew(void) {
	saveIfNeeded();
	resetDrawing();
	saveSettings();
	closeMine();
	showToast(T(S_NEW_DONE));
}

static bool copyFile(const char* from, const char* to) {
	FILE* a = fopen(from, "rb");
	if (!a) return false;
	FILE* b = fopen(to, "wb");
	if (!b) { fclose(a); return false; }
	static u8 buf[16384];
	size_t n;
	bool ok = true;
	while ((n = fread(buf, 1, sizeof(buf), a)) > 0) if (fwrite(buf, 1, n, b) != n) { ok = false; break; }
	fclose(a);
	fclose(b);
	return ok;
}

static void mDuplicate(void) {
	int id = mSelId();
	if (!id) { play(SND_ERROR); return; }
	if (id == curId) saveIfNeeded();
	int nid = nextDrawingId();
	static const char* exts[3] = { "d3d", "thm", "inf" };
	char a[64], b[64];
	for (int k = 0; k < 3; k++) {
		minePath(a, sizeof(a), id, exts[k]);
		minePath(b, sizeof(b), nid, exts[k]);
		if (!copyFile(a, b) && k == 0) { remove(b); errorToast(T(S_SAVE_FAILED)); return; }
	}
	mineScan();
	mSelectId(nid);
	showToast(T(S_COPIED));
	play(SND_OPEN);
}

static void mDelete(void) {
	int id = mSelId();
	if (!id) { play(SND_ERROR); return; }
	if (!mConfirmDel) { mConfirmDel = true; play(SND_TICK); return; }
	mConfirmDel = false;
	static const char* exts[3] = { "d3d", "thm", "inf" };
	char p[64];
	for (int k = 0; k < 3; k++) { minePath(p, sizeof(p), id, exts[k]); remove(p); }
	if (id == curId) { resetDrawing(); saveSettings(); }
	int keep = mPage * G_PER_PAGE + mSel;
	mineScan();
	if (keep >= mCount) keep = mCount - 1;
	if (keep < 0) keep = 0;
	mPage = keep / G_PER_PAGE;
	mSel = keep % G_PER_PAGE;
	showToast(T(S_DRAWING_DELETED));
	play(SND_CLOSE);
}

static void mSetSel(int page, int sel) {
	if (page < 0 || page >= mPages()) return;
	if (page != mPage) { mPage = page; memset(mThumbState, 0, sizeof(mThumbState)); }
	int n = mOnPage();
	mSel = sel < 0 ? 0 : sel >= n ? (n ? n - 1 : 0) : sel;
	mConfirmDel = false;
	play(SND_TICK);
}

// ---------------------------------------------------------------- pantalla
#define M_BTNS 7
static Rect mBtn(int i) {
	Rect r;
	if (i < 2) { r.x = 2 + i * 36; r.w = 34; }
	else { r.x = 74 + (i - 2) * 49; r.w = 47; }
	r.y = BAR_Y; r.h = 42;
	return r;
}

static void drawMineBottom(void) {
	C2D_DrawRectSolid(0, 0, 0.5f, BOT_W, VIEW_H, C2D_Color32(0xE9, 0xEA, 0xEE, 0xFF));
	for (int y = 30; y < VIEW_H; y += 8) C2D_DrawRectSolid(0, y, 0.5f, BOT_W, 4, C2D_Color32(0xE4, 0xE5, 0xEA, 0xFF));
	C2D_DrawRectangle(0, 0, 0.5f, BOT_W, 30, C_HEAD_T, C_HEAD_T, C_HEAD_B, C_HEAD_B);
	C2D_DrawRectSolid(0, 30, 0.5f, BOT_W, 1, C2D_Color32(0x5E, 0xAE, 0xDF, 0xFF));
	drawIcon(icons_newdoc_idx, 16, 15, 20);
	drawText(T(S_MY_DRAWINGS), 30, 6, 0.5f, C_TEXT, 0);
	char buf[48];
	if (mPages() > 1) {
		snprintf(buf, sizeof(buf), T(S_PAGE_FMT), mPage + 1);
		drawText(buf, BOT_W - 8, 8, 0.4f, C_TEXT2, C2D_AlignRight);
	}
	if (!mCount) {
		drawIcon(icons_newdoc_idx, 160, 90, 40);
		drawTextFit(T(S_NONE_SAVED), 160, 118, 0.5f, 300, C_TEXT2, C2D_AlignCenter);
	}
	for (int i = 0; i < mOnPage(); i++) {
		Rect r = gCell(i);
		int id = mIds[mPage * G_PER_PAGE + i];
		bool sel = i == mSel;
		shadowUnder(r.x, r.y, r.w, r.h, 8);
		if (sel) rrectBordered(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 9, C_SEL_LINE, C_SEL_T, C_SEL_B);
		rrectBordered(r.x, r.y, r.w, r.h, 7, C_BTN_LINE, C_WHITE, C2D_Color32(0xF2, 0xF3, 0xF6, 0xFF));
		float tx = r.x + 4, ty = r.y + 4, sc = 0.92f;
		C2D_DrawRectSolid(tx - 1, ty - 1, 0.5f, THUMB_W * sc + 2, THUMB_H * sc + 2, C2D_Color32(0xC8, 0xCA, 0xD0, 0xFF));
		if (mThumbState[i] == 2) C2D_DrawImageAt(gThumbImg[i], tx, ty, 0.5f, NULL, sc, sc);
		else C2D_DrawRectSolid(tx, ty, 0.5f, THUMB_W * sc, THUMB_H * sc, C2D_Color32(0xDD, 0xDF, 0xE4, 0xFF));
		if (id == curId) {
			float bw = textWidth(T(S_OPENED_BADGE), 0.34f) + 10;
			rrect(tx + 2, ty + 2, bw, 13, 6, C_SEL_B, C_SEL_B);
			drawText(T(S_OPENED_BADGE), tx + 7, ty + 2, 0.34f, C_WHITE, 0);
		}
		snprintf(buf, sizeof(buf), T(S_DRAWING_N), id);
		drawTextFit(buf, r.x + 4, r.y + 60, 0.36f, r.w - 8, C_TEXT, 0);
	}

	// barra inferior
	C2D_DrawRectangle(0, VIEW_H, 0.5f, BOT_W, 240 - VIEW_H, C_BAR_T, C_BAR_T, C_BAR_B, C_BAR_B);
	C2D_DrawRectSolid(0, VIEW_H, 0.5f, BOT_W, 1, C2D_Color32(0xA8, 0xAA, 0xB2, 0xFF));
	C2D_DrawRectSolid(0, VIEW_H + 1, 0.5f, BOT_W, 1, C_WHITE);
	bool has = mSelId() != 0;
	for (int i = 0; i < M_BTNS; i++) {
		Rect r = mBtn(i);
		int icon = icons_left_idx;
		const char* label = "";
		bool enabled = true, sel = false;
		switch (i) {
			case 0: icon = icons_left_idx; enabled = mPage > 0; break;
			case 1: icon = icons_right_idx; enabled = mPage < mPages() - 1; break;
			case 2: icon = icons_check_idx; label = T(S_OPEN); enabled = has; break;
			case 3: icon = icons_plus_idx; label = T(S_NEW_SHORT); break;
			case 4: icon = icons_layers_idx; label = T(S_COPY); enabled = has; break;
			case 5: icon = icons_trash_idx; label = T(mConfirmDel ? S_SURE : S_DELETE); enabled = has; sel = mConfirmDel; break;
			default: icon = icons_exit_idx; label = T(S_BACK); break;
		}
		bool p = pressed(r) && enabled;
		float oy = p ? 1 : 0;
		if (sel) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_SEL_LINE, C_SEL_T, C_SEL_B);
		else if (p) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_BTN_LINE, C_BTN_B, C_BTN_T);
		drawIconTinted(icon, r.x + r.w / 2, r.y + (i < 2 ? 21 : 15) + oy, 24, enabled ? 1.0f : 0.3f);
		if (i >= 2) drawTextFit(label, r.x + r.w / 2, r.y + 29 + oy, 0.34f, r.w - 3, sel ? C_WHITE : enabled ? C_TEXT : C_TEXT2, C2D_AlignCenter);
	}
}

static void drawMineTop(float eye, float slider) {
	int id = mSelId();
	if (id && gViewId == id && mViewId == id && gViewN > 0) {
		C2D_DrawRectSolid(0, 0, 0.5f, 400, 240, rgbaToC2D(PAPERS[gViewPaper].rgba, 0xFF));
		for (int i = 0; i < gViewN; i++)
			C2D_DrawImageAt(gViewImg[i], gViewDepth[i] * PARALLAX * slider * eye, 0, 0.5f, NULL, 1.0f, 1.0f);
	} else {
		C2D_DrawRectSolid(0, 0, 0.5f, 400, 240, C2D_Color32(0xE9, 0xEA, 0xEE, 0xFF));
		float o = 2 * PARALLAX * slider * eye;
		drawIcon(icons_newdoc_idx, 200 + o, 100, 48);
		drawText(T(S_MY_DRAWINGS), 200 + o, 132, 0.6f, C_TEXT, C2D_AlignCenter);
		if (!mCount) return;
	}
	if (!id) return;
	char buf[96];
	float o = 3 * PARALLAX * slider * eye;
	float x = 10 + o, y = 196, w = 380, h = 36;
	shadowUnder(x, y, w, h, 10);
	rrectBordered(x, y, w, h, 10, C_BTN_LINE, C2D_Color32(0xFF, 0xFF, 0xFF, 0xF0), C2D_Color32(0xEE, 0xF0, 0xF4, 0xF0));
	snprintf(buf, sizeof(buf), T(S_DRAWING_N), id);
	drawText(buf, x + 10, y + 2, 0.5f, C_TEXT, 0);
	drawTextFit(T(id == curId ? S_OPENED_BADGE : S_TAP_AGAIN), x + 10, y + 20, 0.38f, w - 20, C_TEXT2, 0);
}

static void mineInput(u32 down, u32 up, touchPosition downPos, touchPosition lastTouch) {
	if (down & (KEY_B | KEY_START)) { closeMine(); return; }
	if (down & KEY_A) { mOpen(); return; }
	if (down & KEY_X) { mNew(); return; }
	if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) { if (mSel < mOnPage() - 1) mSetSel(mPage, mSel + 1); else mSetSel(mPage + 1, 0); }
	if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) { if (mSel > 0) mSetSel(mPage, mSel - 1); else mSetSel(mPage - 1, G_PER_PAGE - 1); }
	if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) mSetSel(mPage, mSel + 3 < mOnPage() ? mSel + 3 : mSel);
	if (down & (KEY_DUP | KEY_CPAD_UP)) mSetSel(mPage, mSel >= 3 ? mSel - 3 : mSel);
	if (down & KEY_L) mSetSel(mPage - 1, 0);
	if (down & KEY_R) mSetSel(mPage + 1, 0);

	if (!(up & KEY_TOUCH)) return;
	int x = lastTouch.px, y = lastTouch.py, ox = downPos.px, oy = downPos.py;
	#define MTAP(r) (hit((r), x, y) && hit((r), ox, oy))
	for (int i = 0; i < mOnPage(); i++)
		if (MTAP(gCell(i))) { if (i == mSel) mOpen(); else mSetSel(mPage, i); return; }
	if (MTAP(mBtn(0))) mSetSel(mPage - 1, 0);
	else if (MTAP(mBtn(1))) mSetSel(mPage + 1, 0);
	else if (MTAP(mBtn(2))) mOpen();
	else if (MTAP(mBtn(3))) mNew();
	else if (MTAP(mBtn(4))) mDuplicate();
	else if (MTAP(mBtn(5))) mDelete();
	else if (MTAP(mBtn(6))) closeMine();
	#undef MTAP
}
