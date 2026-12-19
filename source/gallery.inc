// Sketch Plaza, la comunidad de Layer Sketch 3D: publicar el dibujo y la galería con estrellas.
// Se incluye desde main.c (usa sus funciones de dibujo y sus capas).

#include "net.h"

#define G_PER_PAGE 6
#define LAYER_BYTES (CW * CH * 4)

static bool netOn = false;
static bool publishing = false;
static bool inGallery = false;

// Reto de la semana (lo da el servidor, en el idioma de la consola)
static int chState = 0;                // 0 sin pedir, 1 pidiendo, 2 listo, 3 falló
static char chKey[16] = "", chTitle[96] = "";
static bool publishWaitCh = false;     // publicar en cuanto llegue el reto

static void requestChallenge(void) {
	if (chState == 1 || netBusy()) return;
	NetJob j;
	memset(&j, 0, sizeof(j));
	j.type = NJ_CHALLENGE;
	snprintf(j.path, sizeof(j.path), "/api/challenge?lang=%s", langCode());
	if (netStart(&j)) chState = 1;
}

static bool ensureNet(void) {
	if (!netOn) netOn = netInit();
	if (!netOn) errorToast(T(S_NET_INIT_FAIL));
	return netOn;
}

// ================================================================ publicar
// Miniatura 100x60: cada píxel es el promedio de un bloque 4x4 del dibujo compuesto
static u8* makeThumb(void) {
	u8* out = malloc(THUMB_W * THUMB_H * 4);
	if (!out) return NULL;
	u32 pc = PAPERS[paper].rgba;
	for (int ty = 0; ty < THUMB_H; ty++)
		for (int tx = 0; tx < THUMB_W; tx++) {
			float sr = 0, sg = 0, sb = 0;
			for (int dy = 0; dy < 4; dy++)
				for (int dx = 0; dx < 4; dx++) {
					int x = tx * 4 + dx, y = ty * 4 + dy;
					float r = pc >> 24, g = (pc >> 16) & 0xFF, b = (pc >> 8) & 0xFF;
					for (int i = 0; i < nLayers; i++) {
						if (!layers[i]->visible) continue;
						u32 c = layers[i]->px[y * CW + x];
						float a = (c & 0xFF) / 255.0f;
						if (a <= 0) continue;
						r += ((c >> 24) - r) * a;
						g += (((c >> 16) & 0xFF) - g) * a;
						b += (((c >> 8) & 0xFF) - b) * a;
					}
					sr += r; sg += g; sb += b;
				}
			u8* p = out + (ty * THUMB_W + tx) * 4;
			p[0] = sr / 16 + 0.5f; p[1] = sg / 16 + 0.5f; p[2] = sb / 16 + 0.5f; p[3] = 255;
		}
	return out;
}

// El dibujo en el mismo formato que el archivo .d3d
static u8* serializeDrawing(size_t* len) {
	*len = 8 + nLayers * (4 + LAYER_BYTES);
	u8* buf = malloc(*len);
	if (!buf) return NULL;
	u8 hdr[8] = { 'D', '3', 'D', '1', (u8)nLayers, (u8)paper, (u8)activeIndex(), 0 };
	memcpy(buf, hdr, 8);
	u8* p = buf + 8;
	for (int i = 0; i < nLayers; i++) {
		p[0] = (u8)layers[i]->depth; p[1] = layers[i]->visible; p[2] = p[3] = 0;
		memcpy(p + 4, layers[i]->px, LAYER_BYTES);
		p += 4 + LAYER_BYTES;
	}
	return buf;
}

static void publishKeyboard(void) {
	SwkbdState kb;
	char title[128] = "", hint[160];
	bool ch = chState == 2 && chKey[0];
	swkbdInit(&kb, SWKBD_TYPE_NORMAL, ch ? 3 : 2, 30);
	if (ch) snprintf(hint, sizeof(hint), T(S_TITLE_HINT_CH_FMT), chTitle);
	else snprintf(hint, sizeof(hint), "%s", T(S_TITLE_HINT));
	swkbdSetHintText(&kb, hint);
	swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
	swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, T(S_CANCEL), false);
	if (ch) {
		swkbdSetButton(&kb, SWKBD_BUTTON_MIDDLE, T(S_PUBLISH), true);
		swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, T(S_TO_CHALLENGE), true);
	} else swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, T(S_PUBLISH), true);
	SwkbdButton b = swkbdInputText(&kb, title, sizeof(title));
	if (b == SWKBD_BUTTON_LEFT || b == SWKBD_BUTTON_NONE || !title[0]) return;

	NetJob j;
	memset(&j, 0, sizeof(j));
	j.type = NJ_UPLOAD;
	j.post = true;
	snprintf(j.path, sizeof(j.path), "/api/upload");
	netUrlEncode(title, j.title, sizeof(j.title));
	if (ch && b == SWKBD_BUTTON_RIGHT) snprintf(j.challenge, sizeof(j.challenge), "%s", chKey);
	j.remixOf = curRemixOf;
	j.rawThumb = makeThumb();
	j.rawThumbLen = THUMB_W * THUMB_H * 4;
	j.rawData = serializeDrawing(&j.rawDataLen);
	j.rawPng = drawingPNG(&j.rawPngLen);           // vista previa para los enlaces (opcional)
	if (!j.rawThumb || !j.rawData) { free(j.rawThumb); free(j.rawData); free(j.rawPng); errorToast(T(S_NO_MEMORY)); return; }
	if (!netStart(&j)) { free(j.rawThumb); free(j.rawData); free(j.rawPng); errorToast(T(S_PUBLISH_FAIL)); return; }
	publishing = true;
	overlay = OV_NONE;
	play(SND_OPEN);
}

static void startPublish(void) {
	if (publishing || publishWaitCh || netBusy()) { errorToast(T(S_WAIT_CONN)); return; }
	if (!anyDrawn) { errorToast(T(S_DRAW_FIRST)); return; }
	if (!ensureNet()) return;
	if (chState == 0) {
		// primero saber cuál es el reto de esta semana, para ofrecerlo
		requestChallenge();
		if (chState == 1) { publishWaitCh = true; overlay = OV_NONE; showToast(T(S_PREPARING)); return; }
	}
	publishKeyboard();
}

// Píldora de progreso mientras se publica
static void drawPublishing(void) {
	if (!publishing) return;
	char buf[48];
	float pr = netProgress();
	if (pr <= 0.01f) snprintf(buf, sizeof(buf), "%s", T(S_PREPARING));
	else if (pr < 0.999f) snprintf(buf, sizeof(buf), T(S_PUBLISHING_FMT), (int)(pr * 100));
	else snprintf(buf, sizeof(buf), "%s", T(S_WAITING_SERVER));
	float w = 170, x = (BOT_W - w) / 2, y = 30;
	shadowUnder(x, y, w, 30, 10);
	rrectBordered(x, y, w, 30, 10, C_SEL_LINE, C_WHITE, C2D_Color32(0xEC, 0xF6, 0xFD, 0xFF));
	drawIcon(icons_upload_idx, x + 16, y + 15, 20);
	drawTextFit(buf, x + 30, y + 4, 0.42f, w - 36, C_TEXT, 0);
	float bw = w - 40;
	C2D_DrawRectSolid(x + 30, y + 21, 0.5f, bw, 4, C2D_Color32(0xD4, 0xD6, 0xDC, 0xFF));
	C2D_DrawRectSolid(x + 30, y + 21, 0.5f, bw * (pr < 0 ? 0 : pr > 1 ? 1 : pr), 4, C_SEL_B);
}

// ================================================================ galería: datos
typedef struct {
	int id, stars, starred, hidden;
	u64 created;
	char author[48], title[96], remixBy[48];
} GItem;

#define G_TABS_N 4
#define TAB_CH 2
#define TAB_MINE 3
static const StrId G_TABS[G_TABS_N] = { S_TAB_NEW, S_TAB_TOP, S_TAB_CHALLENGE, S_TAB_MINE };
static const char* G_SORT[G_TABS_N] = { "new", "top", "challenge", "mine" };
static GItem gItems[G_PER_PAGE];
static int gCount = 0, gTab = 0, gPage = 0, gSel = 0;
static bool gMore = false, gListLoaded = false, gListFailed = false;
static int gGen = 1;                       // descarta respuestas de listados viejos
static char gErr[96] = "";

static C3D_Tex gThumbTex[G_PER_PAGE];
static C2D_Image gThumbImg[G_PER_PAGE];
static Tex3DS_SubTexture thumbSub = { THUMB_W, THUMB_H, 0.0f, 1.0f, THUMB_W / 128.0f, 1.0f - THUMB_H / 64.0f };
static u8 gThumbState[G_PER_PAGE];        // 0 pendiente, 1 pidiendo, 2 lista, 3 falló

static C3D_Tex gViewTex[MAX_LAYERS];
static C2D_Image gViewImg[MAX_LAYERS];
static s8 gViewDepth[MAX_LAYERS];
static int gViewN = 0, gViewPaper = 0, gViewId = -1, gViewFail = -1, gViewWant = -1;
static bool gTexOk = false;

static u8* gViewRaw = NULL;                 // el dibujo que se ve, tal cual (para el remix)
static size_t gViewRawLen = 0;
static int gActType = NJ_NONE, gActId = 0;  // acción pendiente (estrella, reporte, borrar)
static int gConfirm = 0, gConfirmId = 0;    // 1 = confirmar reporte, 2 = confirmar borrado

static bool galleryAllocTex(void) {
	if (gTexOk) return true;
	int i = 0, k = 0;
	for (; i < G_PER_PAGE; i++) {
		if (!C3D_TexInit(&gThumbTex[i], 128, 64, GPU_RGBA8)) goto fail;
		C3D_TexSetFilter(&gThumbTex[i], GPU_LINEAR, GPU_LINEAR);
		gThumbImg[i].tex = &gThumbTex[i];
		gThumbImg[i].subtex = &thumbSub;
	}
	for (; k < MAX_LAYERS; k++) {
		if (!C3D_TexInit(&gViewTex[k], TEXW, TEXH, GPU_RGBA8)) goto fail;
		C3D_TexSetFilter(&gViewTex[k], GPU_LINEAR, GPU_LINEAR);
		gViewImg[k].tex = &gViewTex[k];
		gViewImg[k].subtex = &canvasSub;
	}
	gTexOk = true;
	return true;
fail:
	while (k-- > 0) C3D_TexDelete(&gViewTex[k]);
	while (i-- > 0) C3D_TexDelete(&gThumbTex[i]);
	return false;
}

static void galleryFreeTex(void) {
	if (!gTexOk) return;
	for (int i = 0; i < G_PER_PAGE; i++) C3D_TexDelete(&gThumbTex[i]);
	for (int k = 0; k < MAX_LAYERS; k++) C3D_TexDelete(&gViewTex[k]);
	gTexOk = false;
}

static void galleryReload(void) {
	gGen++;
	gListLoaded = gListFailed = false;
	gCount = 0;
	gSel = 0;
	gConfirm = 0;
	gErr[0] = 0;
	memset(gThumbState, 0, sizeof(gThumbState));
}

static void openGallery(void) {
	if (!ensureNet()) return;
	if (!galleryAllocTex()) { errorToast(T(S_GALLERY_MEM)); return; }
	inGallery = true;
	overlay = OV_NONE;
	gViewId = gViewFail = gViewWant = -1;
	gViewN = 0;
	galleryReload();
	play(SND_OPEN);
}

static void closeGallery(void) {
	inGallery = false;
	free(gViewRaw);
	gViewRaw = NULL;
	galleryFreeTex();
	play(SND_CLOSE);
}

static GItem* gSelected(void) { return (gSel >= 0 && gSel < gCount) ? &gItems[gSel] : NULL; }

static void parseList(char* s) {
	gCount = 0;
	char* save = NULL;
	char* line = strtok_r(s, "\n", &save);
	if (!line) return;
	gMore = strlen(line) > 3 && line[3] == '1';
	while ((line = strtok_r(NULL, "\n", &save)) && gCount < G_PER_PAGE) {
		char* f[8];
		int n = 0;
		char* p = line;
		while (n < 8) {
			f[n++] = p;
			char* t = strchr(p, '\t');
			if (!t) break;
			*t = 0;
			p = t + 1;
		}
		if (n < 7) continue;
		GItem* it = &gItems[gCount++];
		it->id = atoi(f[0]);
		it->stars = atoi(f[1]);
		it->starred = atoi(f[2]);
		it->created = strtoull(f[3], NULL, 10);
		it->hidden = atoi(f[4]);
		snprintf(it->author, sizeof(it->author), "%s", f[5]);
		snprintf(it->title, sizeof(it->title), "%s", f[6]);
		snprintf(it->remixBy, sizeof(it->remixBy), "%s", n > 7 ? f[7] : "");
	}
}

static void loadThumb(int idx, const u8* rgba) {
	u32* t = (u32*)gThumbTex[idx].data;
	memset(t, 0, 128 * 64 * 4);
	for (int y = 0; y < THUMB_H; y++)
		for (int x = 0; x < THUMB_W; x++) {
			const u8* p = rgba + (y * THUMB_W + x) * 4;
			u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
			t[((((y >> 3) * (128 >> 3)) + (x >> 3)) << 6) | m] = ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
		}
	C3D_TexFlush(&gThumbTex[idx]);
}

static bool loadView(int id, const u8* raw, size_t len) {
	if (len < 8 || memcmp(raw, "D3D1", 4) != 0) return false;
	int n = raw[4];
	if (n < 1 || n > MAX_LAYERS || len != 8 + (size_t)n * (4 + LAYER_BYTES)) return false;
	gViewN = 0;
	gViewPaper = raw[5] < NUM_PAPERS ? raw[5] : 0;
	for (int k = 0; k < MAX_LAYERS; k++) gViewImg[k].tex = &gViewTex[k];   // deshacer el orden anterior
	const u8* p = raw + 8;
	for (int i = 0; i < n; i++, p += 4 + LAYER_BYTES) {
		if (!p[1]) continue;   // capa oculta por su autor
		const u32* src = (const u32*)(p + 4);
		u32* t = (u32*)gViewTex[gViewN].data;
		memset(t, 0, TEXW * TEXH * 4);
		for (int y = 0; y < CH; y++)
			for (int x = 0; x < CW; x++) t[texIndex(x, y)] = src[y * CW + x];
		C3D_TexFlush(&gViewTex[gViewN]);
		gViewDepth[gViewN] = (s8)p[0];
		gViewN++;
	}
	// ordenar de atrás hacia delante (las texturas se intercambian por índice de imagen)
	for (int a = 0; a < gViewN; a++)
		for (int b = a + 1; b < gViewN; b++)
			if (gViewDepth[b] < gViewDepth[a]) {
				s8 d = gViewDepth[a]; gViewDepth[a] = gViewDepth[b]; gViewDepth[b] = d;
				C2D_Image im = gViewImg[a]; gViewImg[a] = gViewImg[b]; gViewImg[b] = im;
			}
	gViewId = id;
	return true;
}

// ================================================================ red: resultados y cola
static void netDispatch(void) {
	NetJob r;
	if (!netOn || !netPoll(&r)) return;
	switch (r.type) {
		case NJ_UPLOAD:
			publishing = false;
			if (r.ok) { showToast(T(S_PUBLISHED)); play(SND_OPEN); if (inGallery) galleryReload(); }
			else errorToast(r.err);
			break;
		case NJ_LIST:
			if (r.tag != gGen) break;
			if (r.ok && r.resp) { parseList((char*)r.resp); gListLoaded = true; }
			else { gListFailed = true; snprintf(gErr, sizeof(gErr), "%s", r.err); }
			break;
		case NJ_THUMB: {
			int gen = r.tag >> 4, idx = r.tag & 15;
			if (gen != gGen || !inGallery || idx >= G_PER_PAGE) break;
			if (r.ok && r.respLen == THUMB_W * THUMB_H * 4) { loadThumb(idx, r.resp); gThumbState[idx] = 2; }
			else gThumbState[idx] = 3;
			break;
		}
		case NJ_DATA:
			if (!inGallery) break;
			if (r.ok && loadView(r.tag, r.resp, r.respLen)) {
				free(gViewRaw);
				gViewRaw = r.resp;          // se queda para poder hacer remix
				gViewRawLen = r.respLen;
				r.resp = NULL;
			} else gViewFail = r.tag;
			gViewWant = -1;
			break;
		case NJ_STAR:
			if (r.ok && r.resp) {
				int stars = 0, on = 0;
				sscanf((char*)r.resp, "OK\t%d\t%d", &stars, &on);
				for (int i = 0; i < gCount; i++)
					if (gItems[i].id == r.tag) { gItems[i].stars = stars; gItems[i].starred = on; }
				play(on ? SND_OPEN : SND_CLOSE);
			} else errorToast(r.err);
			break;
		case NJ_REPORT:
			if (r.ok) { showToast(T(S_THANKS_REPORT)); play(SND_TICK); }
			else errorToast(r.err);
			break;
		case NJ_CHALLENGE:
			chState = 3;
			if (r.ok && r.resp && sscanf((char*)r.resp, "OK\t%15[^\t]\t%95[^\t\n]", chKey, chTitle) == 2) chState = 2;
			if (publishWaitCh) { publishWaitCh = false; publishKeyboard(); }
			break;
		case NJ_DELETE:
			if (r.ok) { showToast(T(S_DRAWING_DELETED)); play(SND_CLOSE); galleryReload(); }
			else errorToast(r.err);
			break;
		default: break;
	}
	free(r.resp);
}

static void galleryPump(void) {
	if (!inGallery || netBusy()) return;
	NetJob j;
	memset(&j, 0, sizeof(j));
	if (gActType != NJ_NONE) {
		j.type = gActType;
		j.tag = gActId;
		j.post = true;
		snprintf(j.path, sizeof(j.path), "/api/d/%d/%s", gActId,
		         gActType == NJ_STAR ? "star" : gActType == NJ_REPORT ? "report" : "delete");
		gActType = NJ_NONE;
		netStart(&j);
		return;
	}
	if (chState == 0) { requestChallenge(); return; }
	if (!gListLoaded && !gListFailed) {
		j.type = NJ_LIST;
		j.tag = gGen;
		snprintf(j.path, sizeof(j.path), "/api/list?sort=%s&page=%d", G_SORT[gTab], gPage);
		netStart(&j);
		return;
	}
	if (!gListLoaded) return;
	GItem* s = gSelected();
	if (s && s->id != gViewId && s->id != gViewFail) {
		j.type = NJ_DATA;
		j.tag = s->id;
		gViewWant = s->id;
		snprintf(j.path, sizeof(j.path), "/api/d/%d/data", s->id);
		netStart(&j);
		return;
	}
	for (int i = 0; i < gCount; i++)
		if (gThumbState[i] == 0) {
			gThumbState[i] = 1;
			j.type = NJ_THUMB;
			j.tag = (gGen << 4) | i;
			snprintf(j.path, sizeof(j.path), "/api/d/%d/thumb", gItems[i].id);
			netStart(&j);
			return;
		}
}

// ================================================================ galería: dibujo
static Rect gTabRect(int i) { Rect r = { 3 + i * 79, 3, 77, 24 }; return r; }
static Rect gCell(int i) { Rect r = { 6 + (i % 3) * 104, 32 + (i / 3) * 80, 100, 76 }; return r; }
#define G_BTNS 6
static Rect gBtn(int i) { Rect r = { 2 + i * 53, BAR_Y, 51, 42 }; return r; }

// Recorta el texto con "…" para que quepa en maxW
static void fitText(const char* s, float sc, float maxW, char* out, size_t sz) {
	snprintf(out, sz, "%s", s);
	if (textWidth(out, sc) <= maxW) return;
	size_t l = strlen(out);
	while (l > 0) {
		do l--; while (l > 0 && ((u8)out[l] & 0xC0) == 0x80);   // no cortar un carácter UTF-8
		snprintf(out + l, sz - l, "…");
		if (textWidth(out, sc) <= maxW) return;
	}
}

static void timeAgo(u64 createdMs, char* out, size_t sz) {
	u64 now = osGetTime() - 2208988800000ULL;   // osGetTime cuenta desde 1900
	s64 d = (s64)(now - createdMs) / 1000;
	if (d < 0) d = 0;
	if (d < 60) snprintf(out, sz, "%s", T(S_NOW));
	else if (d < 3600) snprintf(out, sz, T(S_AGO_MIN), (int)(d / 60));
	else if (d < 86400) snprintf(out, sz, T(S_AGO_H), (int)(d / 3600));
	else if (d < 86400 * 30) snprintf(out, sz, T(S_AGO_D), (int)(d / 86400));
	else if (d < 86400 * 60) snprintf(out, sz, "%s", T(S_AGO_MONTH1));
	else snprintf(out, sz, T(S_AGO_MONTHS), (int)(d / (86400 * 30)));
}

static void drawGalleryBottom(void) {
	// fondo a rayas suaves, como el menú del sistema
	C2D_DrawRectSolid(0, 0, 0.5f, BOT_W, VIEW_H, C2D_Color32(0xE9, 0xEA, 0xEE, 0xFF));
	for (int y = 30; y < VIEW_H; y += 8) C2D_DrawRectSolid(0, y, 0.5f, BOT_W, 4, C2D_Color32(0xE4, 0xE5, 0xEA, 0xFF));
	C2D_DrawRectangle(0, 0, 0.5f, BOT_W, 30, C_HEAD_T, C_HEAD_T, C_HEAD_B, C_HEAD_B);
	C2D_DrawRectSolid(0, 30, 0.5f, BOT_W, 1, C2D_Color32(0x5E, 0xAE, 0xDF, 0xFF));
	for (int i = 0; i < G_TABS_N; i++) {
		Rect r = gTabRect(i);
		bool sel = i == gTab, p = pressed(r);
		if (sel) rrectBordered(r.x, r.y + p, r.w, r.h, 8, C_SEL_LINE, C_SEL_T, C_SEL_B);
		else rrectBordered(r.x, r.y + p, r.w, r.h, 8, C_BTN_LINE, p ? C_BTN_B : C_BTN_T, p ? C_BTN_T : C_BTN_B);
		drawTextFit(T(G_TABS[i]), r.x + r.w / 2, r.y + 4 + p, 0.44f, r.w - 8, sel ? C_WHITE : C_TEXT, C2D_AlignCenter);
	}

	const char* msg = NULL;
	if (!gListLoaded && !gListFailed) msg = T(S_LOADING);
	else if (gListFailed) msg = gErr[0] ? gErr : T(S_CANT_CONNECT);
	else if (gCount == 0) msg = T(gTab == TAB_MINE ? S_NONE_MINE : gTab == TAB_CH ? S_NONE_CHALLENGE : S_NONE);
	if (msg) {
		drawIcon(gListFailed ? icons_globe_idx : icons_people_idx, 160, 90, 40);
		drawTextFit(msg, 160, 118, 0.5f, 300, C_TEXT2, C2D_AlignCenter);
		if (gListFailed) drawTextFit(T(S_TAP_RETRY), 160, 140, 0.4f, 300, C_TEXT2, C2D_AlignCenter);
	}

	char buf[128];
	for (int i = 0; i < gCount; i++) {
		Rect r = gCell(i);
		GItem* it = &gItems[i];
		bool sel = i == gSel;
		shadowUnder(r.x, r.y, r.w, r.h, 8);
		if (sel) rrectBordered(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 9, C_SEL_LINE, C_SEL_T, C_SEL_B);
		rrectBordered(r.x, r.y, r.w, r.h, 7, C_BTN_LINE, C_WHITE, C2D_Color32(0xF2, 0xF3, 0xF6, 0xFF));
		float tx = r.x + 4, ty = r.y + 4, sc = 0.92f;
		C2D_DrawRectSolid(tx - 1, ty - 1, 0.5f, THUMB_W * sc + 2, THUMB_H * sc + 2, C2D_Color32(0xC8, 0xCA, 0xD0, 0xFF));
		if (gThumbState[i] == 2) C2D_DrawImageAt(gThumbImg[i], tx, ty, 0.5f, NULL, sc, sc);
		else C2D_DrawRectSolid(tx, ty, 0.5f, THUMB_W * sc, THUMB_H * sc, C2D_Color32(0xDD, 0xDF, 0xE4, 0xFF));
		if (it->hidden) {
			C2D_DrawRectSolid(tx, ty + 18, 0.5f, THUMB_W * sc, 16, C2D_Color32(0xE0, 0x50, 0x50, 0xD0));
			drawTextFit(T(S_HIDDEN_BADGE), tx + THUMB_W * sc / 2, ty + 19, 0.38f, THUMB_W * sc - 4, C_WHITE, C2D_AlignCenter);
		}
		fitText(it->title, 0.36f, 64, buf, sizeof(buf));
		drawText(buf, r.x + 4, r.y + 60, 0.36f, C_TEXT, 0);
		drawIconTinted(it->starred ? icons_star_idx : icons_staroff_idx, r.x + r.w - 22, r.y + 66, 11, 1.0f);
		snprintf(buf, sizeof(buf), "%d", it->stars);
		drawText(buf, r.x + r.w - 15, r.y + 60, 0.36f, C_TEXT2, 0);
	}

	// barra inferior
	C2D_DrawRectangle(0, VIEW_H, 0.5f, BOT_W, 240 - VIEW_H, C_BAR_T, C_BAR_T, C_BAR_B, C_BAR_B);
	C2D_DrawRectSolid(0, VIEW_H, 0.5f, BOT_W, 1, C2D_Color32(0xA8, 0xAA, 0xB2, 0xFF));
	C2D_DrawRectSolid(0, VIEW_H + 1, 0.5f, BOT_W, 1, C_WHITE);
	GItem* s = gSelected();
	bool mine = gTab == TAB_MINE;
	for (int i = 0; i < G_BTNS; i++) {
		Rect r = gBtn(i);
		int icon;
		const char* label;
		bool enabled = true, sel = false;
		switch (i) {
			case 0: icon = icons_left_idx; label = T(S_PREV); enabled = gPage > 0; break;
			case 1: icon = icons_right_idx; label = T(S_NEXT); enabled = gMore; break;
			case 2: icon = s && s->starred ? icons_star_idx : icons_staroff_idx; label = T(s && s->starred ? S_LIKED : S_STAR);
			        enabled = s && !s->hidden; sel = s && s->starred; break;
			case 3: icon = icons_newdoc_idx; label = T(S_REMIX); enabled = s && !s->hidden && gViewId == s->id; break;
			case 4:
				if (mine) { icon = icons_trash_idx; label = T(gConfirm == 2 ? S_SURE : S_DELETE); sel = gConfirm == 2; }
				else { icon = icons_flag_idx; label = T(gConfirm == 1 ? S_SURE : S_REPORT); sel = gConfirm == 1; }
				enabled = s != NULL;
				break;
			default: icon = icons_exit_idx; label = T(S_BACK); break;
		}
		bool p = pressed(r) && enabled;
		float oy = p ? 1 : 0;
		if (sel) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_SEL_LINE, C_SEL_T, C_SEL_B);
		else if (p) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_BTN_LINE, C_BTN_B, C_BTN_T);
		drawIconTinted(icon, r.x + r.w / 2, r.y + 15 + oy, 24, enabled ? 1.0f : 0.3f);
		drawTextFit(label, r.x + r.w / 2, r.y + 29 + oy, 0.34f, r.w - 3, sel ? C_WHITE : enabled ? C_TEXT : C_TEXT2, C2D_AlignCenter);
	}
	if (gListLoaded && (gPage > 0 || gMore)) {
		snprintf(buf, sizeof(buf), T(S_PAGE_FMT), gPage + 1);
		drawText(buf, BOT_W - 6, VIEW_H - 14, 0.34f, C_TEXT2, C2D_AlignRight);
	}
}

// En la pestaña Reto: el tema de la semana, flotando arriba
static void drawChallengePill(float se) {
	if (gTab != TAB_CH || chState != 2) return;
	char buf[128];
	snprintf(buf, sizeof(buf), T(S_CHALLENGE_FMT), chTitle);
	float o = 4 * PARALLAX * se;
	float w = textWidth(buf, 0.5f) + 44;
	if (w > 390) w = 390;
	float x = 200 - w / 2 + o;
	shadowUnder(x, 6, w, 26, 13);
	rrectBordered(x, 6, w, 26, 13, C_SEL_LINE, C_SEL_T, C_SEL_B);
	drawIcon(icons_star_idx, x + 16, 19, 18);
	drawTextFit(buf, x + 28, 10, 0.5f, w - 36, C_WHITE, 0);
}

static void drawGalleryTop(float eye, float slider) {
	GItem* s = gSelected();
	bool ready = s && gViewId == s->id;
	if (ready) {
		C2D_DrawRectSolid(0, 0, 0.5f, 400, 240, rgbaToC2D(PAPERS[gViewPaper].rgba, 0xFF));
		for (int i = 0; i < gViewN; i++)
			C2D_DrawImageAt(gViewImg[i], gViewDepth[i] * PARALLAX * slider * eye, 0, 0.5f, NULL, 1.0f, 1.0f);
	} else if (s && gThumbState[gSel] == 2) {
		// vista previa borrosa mientras llega el dibujo completo
		C2D_DrawImageAt(gThumbImg[gSel], 0, 0, 0.5f, NULL, 4.0f, 4.0f);
	} else {
		C2D_DrawRectSolid(0, 0, 0.5f, 400, 240, C2D_Color32(0xE9, 0xEA, 0xEE, 0xFF));
		float o = 2 * PARALLAX * slider * eye;
		drawIcon(icons_people_idx, 200 + o, 96, 48);
		drawText("Sketch Plaza", 200 + o, 128, 0.6f, C_TEXT, C2D_AlignCenter);
		drawTextFit(T(gCount ? S_PICK_BELOW : S_FROM_OTHERS), 200 + o, 154, 0.45f, 380, C_TEXT2, C2D_AlignCenter);
		drawChallengePill(slider * eye);
		return;
	}

	// Tarjeta con la información (flota delante del dibujo)
	char buf[128], when[32];
	float o = 3 * PARALLAX * slider * eye;
	float x = 10 + o, y = 196, w = 380, h = 36;
	shadowUnder(x, y, w, h, 10);
	rrectBordered(x, y, w, h, 10, C_BTN_LINE, C2D_Color32(0xFF, 0xFF, 0xFF, 0xF0), C2D_Color32(0xEE, 0xF0, 0xF4, 0xF0));
	fitText(s->title, 0.5f, 250, buf, sizeof(buf));
	drawText(buf, x + 10, y + 2, 0.5f, C_TEXT, 0);
	timeAgo(s->created, when, sizeof(when));
	char by[80];
	fitText(s->author, 0.38f, 150, by, sizeof(by));
	snprintf(buf, sizeof(buf), T(S_BY_FMT), by, when);
	if (s->remixBy[0]) {
		char rb[64], rm[96];
		fitText(s->remixBy, 0.38f, 90, rb, sizeof(rb));
		snprintf(rm, sizeof(rm), T(S_REMIX_OF_FMT), rb);
		size_t l = strlen(buf);
		snprintf(buf + l, sizeof(buf) - l, "  ·  %s", rm);
	}
	drawText(buf, x + 10, y + 20, 0.38f, C_TEXT2, 0);
	drawIcon(s->starred ? icons_star_idx : icons_staroff_idx, x + w - 52, y + h / 2, 22);
	snprintf(buf, sizeof(buf), "%d", s->stars);
	drawText(buf, x + w - 38, y + 8, 0.55f, C_TEXT, 0);
	if (gTab == TAB_CH) drawChallengePill(slider * eye);
	else if (!ready && s->id != gViewFail) drawTextFit(T(S_LOADING_3D), 390 + o, 8, 0.42f, 250, C_TEXT, C2D_AlignRight);
	if (s->id == gViewFail) drawTextFit(T(S_CANT_LOAD), 390 + o, 8, 0.42f, 250, C_TEXT, C2D_AlignRight);
}

// ================================================================ galería: controles
static void gChangePage(int page) {
	gPage = page;
	gViewId = -1;
	galleryReload();
	play(SND_TICK);
}

static void gChangeTab(int tab) {
	gTab = tab;
	gPage = 0;
	gMore = false;
	galleryReload();
	play(SND_TICK);
}

static void gStar(void) {
	GItem* s = gSelected();
	if (!s || s->hidden) { play(SND_ERROR); return; }
	gActType = NJ_STAR;
	gActId = s->id;
}

static void gFlagOrDelete(void) {
	GItem* s = gSelected();
	if (!s) { play(SND_ERROR); return; }
	int kind = gTab == TAB_MINE ? 2 : 1;
	if (gConfirm == kind && gConfirmId == s->id) {
		gActType = kind == 2 ? NJ_DELETE : NJ_REPORT;
		gActId = s->id;
		gConfirm = 0;
	} else {
		gConfirm = kind;
		gConfirmId = s->id;
		play(SND_TICK);
	}
}

// Remix: copia el dibujo que se está viendo a "Mis dibujos" y lo abre para editarlo
static void gRemix(void) {
	GItem* s = gSelected();
	if (!s || s->hidden) { play(SND_ERROR); return; }
	if (!gViewRaw || gViewId != s->id) { errorToast(T(S_REMIX_WAIT)); return; }
	saveIfNeeded();
	ensureDirs();
	int id = nextDrawingId();
	char p[64];
	minePath(p, sizeof(p), id, "d3d");
	FILE* f = fopen(p, "wb");
	bool ok = f && fwrite(gViewRaw, 1, gViewRawLen, f) == gViewRawLen;
	if (f) fclose(f);
	if (!ok || !loadDrawingId(id)) { remove(p); errorToast(T(S_SAVE_FAILED)); return; }
	curRemixOf = s->id;
	snprintf(curRemixBy, sizeof(curRemixBy), "%s", s->author);
	saveDrawing();                 // guarda también la miniatura y el crédito
	closeGallery();
	showToast(T(S_REMIX_DONE));
	play(SND_OPEN);
}

static void gSelect(int i) {
	if (i < 0 || i >= gCount || i == gSel) return;
	gSel = i;
	gConfirm = 0;
	play(SND_TICK);
}

static void galleryInput(u32 down, u32 up, touchPosition downPos, touchPosition lastTouch) {
	if (down & (KEY_B | KEY_START)) { closeGallery(); return; }
	if (down & KEY_L) gChangeTab((gTab + G_TABS_N - 1) % G_TABS_N);
	if (down & KEY_R) gChangeTab((gTab + 1) % G_TABS_N);
	if (down & KEY_A) gStar();
	if (down & (KEY_DRIGHT | KEY_CPAD_RIGHT)) {
		if (gSel < gCount - 1) gSelect(gSel + 1);
		else if (gMore) gChangePage(gPage + 1);
	}
	if (down & (KEY_DLEFT | KEY_CPAD_LEFT)) {
		if (gSel > 0) gSelect(gSel - 1);
		else if (gPage > 0) gChangePage(gPage - 1);
	}
	if (down & (KEY_DDOWN | KEY_CPAD_DOWN)) gSelect(gSel + 3 < gCount ? gSel + 3 : gSel);
	if (down & (KEY_DUP | KEY_CPAD_UP)) gSelect(gSel - 3 >= 0 ? gSel - 3 : gSel);

	if (!(up & KEY_TOUCH)) return;
	int x = lastTouch.px, y = lastTouch.py, ox = downPos.px, oy = downPos.py;
	#define GTAP(r) (hit((r), x, y) && hit((r), ox, oy))
	for (int i = 0; i < G_TABS_N; i++) if (GTAP(gTabRect(i))) { if (i != gTab || gListFailed) gChangeTab(i); return; }
	for (int i = 0; i < gCount; i++) if (GTAP(gCell(i))) { gSelect(i); return; }
	if (GTAP(gBtn(0)) && gPage > 0) gChangePage(gPage - 1);
	else if (GTAP(gBtn(1)) && gMore) gChangePage(gPage + 1);
	else if (GTAP(gBtn(2))) gStar();
	else if (GTAP(gBtn(3))) gRemix();
	else if (GTAP(gBtn(4))) gFlagOrDelete();
	else if (GTAP(gBtn(5))) closeGallery();
	#undef GTAP
}
