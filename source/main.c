// Layer Sketch 3D - dibuja en la pantalla táctil por capas; cada capa tiene una
// profundidad y la pantalla de arriba muestra el dibujo en 3D real.

#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>

#include "icons.h"      // índices del atlas (generado por tex3ds)
#include "icons_t3x.h"  // el atlas incrustado
#include "lang.h"       // textos en el idioma de la consola
#include "net.h"        // Sketch Plaza (red)

// ---------------------------------------------------------------- tamaños
#define CW 400              // lienzo = pantalla de arriba
#define CH 240
#define TEXW 512
#define TEXH 256
#define BOT_W 320
#define VIEW_S 0.8f         // el lienzo se ve al 80% en la pantalla táctil
#define VIEW_H 192          // 240 * 0.8
#define BAR_Y 196
#define MAX_LAYERS 6
#define MIN_DEPTH -5
#define MAX_DEPTH 5
#define PARALLAX 1.8f       // píxeles por nivel de profundidad con el 3D al máximo
#define MAX_UNDO 12

#define SAVE_DIR  "sdmc:/3ds/Dibujo3D"
#define SAVE_FILE "sdmc:/3ds/Dibujo3D/dibujo.d3d"     // versión antigua: un solo dibujo
#define MINE_DIR  "sdmc:/3ds/Dibujo3D/dibujos"       // ahora: NNNN.d3d + NNNN.thm (miniatura) + NNNN.inf
#define THUMB_W 100
#define THUMB_H 60

// ---------------------------------------------------------------- colores UI
#define UI_BG      C2D_Color32(0x1B, 0x1E, 0x29, 0xFF)
#define UI_PANEL   C2D_Color32(0x26, 0x2A, 0x38, 0xFF)
#define UI_BTN     C2D_Color32(0x33, 0x39, 0x4D, 0xFF)
#define UI_BTN_ON  C2D_Color32(0x7C, 0x8C, 0xFF, 0xFF)
#define UI_TEXT    C2D_Color32(0xF2, 0xF3, 0xF7, 0xFF)
#define UI_DIM     C2D_Color32(0x9A, 0xA0, 0xB4, 0xFF)
#define UI_DARK    C2D_Color32(0x12, 0x14, 0x1C, 0xFF)
#define UI_PILL    C2D_Color32(0x12, 0x14, 0x1C, 0xB0)

// Colores en formato del lienzo: 0xRRGGBBAA
static const u32 PALETTE[32] = {
	0x000000FF, 0x3C3C3CFF, 0x7F7F7FFF, 0xBDBDBDFF, 0xFFFFFFFF, 0x5A3A22FF, 0x9C6B3FFF, 0xE8C9A0FF,
	0xB71C1CFF, 0xE53935FF, 0xFF8A80FF, 0xF06292FF, 0xAD1457FF, 0x7B1FA2FF, 0xBA68C8FF, 0x4527A0FF,
	0x1A237EFF, 0x1E88E5FF, 0x64B5F6FF, 0x00ACC1FF, 0x80DEEAFF, 0x00695CFF, 0x43A047FF, 0x9CCC65FF,
	0x1B5E20FF, 0xC0CA33FF, 0xFFEB3BFF, 0xFFC107FF, 0xFB8C00FF, 0xF4511EFF, 0xFFCCBCFF, 0xFFF59DFF,
};
static const float SIZES[6] = { 0.8f, 1.6f, 3.0f, 5.0f, 8.0f, 13.0f };

typedef struct { const char* name; u32 rgba; } Paper;
static const Paper PAPERS[] = {
	{ "Blanco", 0xFFFFFFFF }, { "Crema", 0xF6EEDCFF }, { "Cielo", 0xBFE3F5FF },
	{ "Gris", 0x8A8F9CFF }, { "Noche", 0x1A1D2BFF }, { "Negro", 0x000000FF },
};
#define NUM_PAPERS (int)(sizeof(PAPERS) / sizeof(PAPERS[0]))

// ---------------------------------------------------------------- capas
typedef struct {
	int id;
	s8 depth;
	bool visible;
	bool dirty;
	u32* px;            // CW*CH, 0xRRGGBBAA
	C3D_Tex tex;
	C2D_Image img;
} Layer;

static Layer* layers[MAX_LAYERS];   // ordenadas de atrás (0) hacia delante
static int nLayers = 0;
static Layer* active = NULL;
static int nextLayerId = 1;
static Tex3DS_SubTexture canvasSub = { CW, CH, 0.0f, 1.0f, (float)CW / TEXW, 1.0f - (float)CH / TEXH };

typedef struct { int layerId; int group; u32* px; } Snapshot;   // group: snapshots que se deshacen juntos
static Snapshot undoStack[MAX_UNDO], redoStack[MAX_UNDO];
static int nUndo = 0, nRedo = 0;
static int snapGroup = 0;

// ---------------------------------------------------------------- estado
enum { TOOL_PEN, TOOL_ERASER, TOOL_FILL };
enum { OV_NONE, OV_COLORS, OV_SIZES, OV_LAYERS, OV_MENU, OV_HELP, OV_CODE };
enum { SHAPE_FREE, SHAPE_LINE, SHAPE_RECT, SHAPE_OVAL, NUM_SHAPES };
static const float OPACITIES[4] = { 0.25f, 0.5f, 0.75f, 1.0f };

static int tool = TOOL_PEN;
static u32 color = 0x000000FF;
static int sizeIdx = 2;
static int shape = SHAPE_FREE;
static int opacityIdx = 3;

// Trazo en curso: la capa tal como estaba al empezar (la copia de deshacer) y la
// cobertura máxima de cada píxel, para que la opacidad no se acumule al solaparse.
static u32* strokeBase = NULL;
static u8* strokeMask = NULL;

// Zoom del lienzo en la pantalla táctil
static const float ZOOMS[3] = { 0.8f, 1.6f, 3.2f };
static int zoomIdx = 0;
static float viewOX = 0, viewOY = 0;      // esquina del lienzo visible (en píxeles del lienzo)
static int paper = 0;
static int overlay = OV_NONE;
static bool dimOthers = true;
static bool anyDrawn = false;
// confirmación de "vaciar capa" / "borrar todo": hay que tocar dos veces en 3 s
enum { CONFIRM_NONE, CONFIRM_LAYER, CONFIRM_ALL };
static int confirmWhat = CONFIRM_NONE;
static u64 confirmUntil = 0;
static bool confirming(int what) { return confirmWhat == what && osGetTime() < confirmUntil; }
static bool unsaved = false;

// ---------------------------------------------------------------- modo balanceo
// Sin 3D (2DS, o el deslizador abajo) las capas se mecen de lado según su
// profundidad, para que el volumen se note igual.
#define SETTINGS_FILE "sdmc:/3ds/Dibujo3D/ajustes.txt"
static bool wiggleOn = true;
static int curId = 0;                 // dibujo abierto (0 = nuevo, aún sin archivo)
static int curRemixOf = 0;            // si es un remix: id del original en Sketch Plaza
static char curRemixBy[48] = "";

static void loadSettings(void) {
	FILE* f = fopen(SETTINGS_FILE, "r");
	if (!f) return;
	char line[64];
	while (fgets(line, sizeof(line), f))
		if (!strncmp(line, "balanceo=", 9)) wiggleOn = line[9] != '0';
		else if (!strncmp(line, "actual=", 7)) curId = atoi(line + 7);
	fclose(f);
}

static void saveSettings(void) {
	mkdir("sdmc:/3ds", 0777);
	mkdir("sdmc:/3ds/Dibujo3D", 0777);
	FILE* f = fopen(SETTINGS_FILE, "w");
	if (!f) return;
	fprintf(f, "balanceo=%d\nactual=%d\n", wiggleOn ? 1 : 0, curId);
	fclose(f);
}

static bool wiggleActive(float slider) { return wiggleOn && slider <= 0.0f; }

// Valor que sustituye al deslizador en la vista sin 3D: va de -1.3 a 1.3 en un ciclo de 2,4 s.
static float viewAmount(float slider) {
	if (!wiggleActive(slider)) return slider;
	return 1.3f * sinf((float)(osGetTime() % 2400) * (2.0f * (float)M_PI / 2400.0f));
}

static C2D_TextBuf textBuf, measBuf;
static char toast[96] = "";
static u64 toastUntil = 0;

static void showToast(const char* m) { snprintf(toast, sizeof(toast), "%s", m); toastUntil = osGetTime() + 1800; }

static u32 rgbaToC2D(u32 c, u8 a) { return C2D_Color32(c >> 24, (c >> 16) & 0xFF, (c >> 8) & 0xFF, a); }

// ================================================================ textura
static inline u32 texIndex(int x, int y) {
	u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
	return ((((y >> 3) * (TEXW >> 3)) + (x >> 3)) << 6) | m;
}

static inline void putPixel(Layer* L, int x, int y, u32 c) {
	L->px[y * CW + x] = c;
	((u32*)L->tex.data)[texIndex(x, y)] = c;
}

static void uploadLayer(Layer* L) {
	u32* t = (u32*)L->tex.data;
	for (int y = 0; y < CH; y++)
		for (int x = 0; x < CW; x++)
			t[texIndex(x, y)] = L->px[y * CW + x];
	L->dirty = true;
}

static Layer* newLayer(s8 depth) {
	Layer* L = calloc(1, sizeof(Layer));
	if (!L) return NULL;
	L->px = calloc(CW * CH, sizeof(u32));
	if (!L->px || !C3D_TexInit(&L->tex, TEXW, TEXH, GPU_RGBA8)) { free(L->px); free(L); return NULL; }
	memset(L->tex.data, 0, TEXW * TEXH * 4);
	C3D_TexSetFilter(&L->tex, GPU_LINEAR, GPU_LINEAR);
	L->img.tex = &L->tex;
	L->img.subtex = &canvasSub;
	L->id = nextLayerId++;
	L->depth = depth;
	L->visible = true;
	L->dirty = true;
	return L;
}

static void freeLayer(Layer* L) {
	C3D_TexDelete(&L->tex);
	free(L->px);
	free(L);
}

static Layer* layerById(int id) {
	for (int i = 0; i < nLayers; i++) if (layers[i]->id == id) return layers[i];
	return NULL;
}

// Mantener las capas ordenadas por profundidad (las de atrás primero)
static void sortLayers(void) {
	for (int i = 1; i < nLayers; i++) {
		Layer* k = layers[i];
		int j = i - 1;
		while (j >= 0 && layers[j]->depth > k->depth) { layers[j + 1] = layers[j]; j--; }
		layers[j + 1] = k;
	}
}

static int activeIndex(void) {
	for (int i = 0; i < nLayers; i++) if (layers[i] == active) return i;
	return 0;
}

// ================================================================ deshacer
static void clearStack(Snapshot* s, int* n) {
	strokeBase = NULL;
	for (int i = 0; i < *n; i++) free(s[i].px);
	*n = 0;
}

static void pushSnap(Snapshot* s, int* n, Layer* L, int group) {
	if (*n == MAX_UNDO) { free(s[0].px); memmove(&s[0], &s[1], (MAX_UNDO - 1) * sizeof(Snapshot)); (*n)--; }
	u32* copy = malloc(CW * CH * 4);
	if (!copy) return;
	memcpy(copy, L->px, CW * CH * 4);
	s[*n].layerId = L->id;
	s[*n].group = group;
	s[*n].px = copy;
	(*n)++;
}

static void beginEdit(Layer* L) {
	pushSnap(undoStack, &nUndo, L, ++snapGroup);
	clearStack(redoStack, &nRedo);
	unsaved = true;
}

static bool restore(Snapshot* from, int* nFrom, Snapshot* to, int* nTo) {
	strokeBase = NULL;
	bool done = false;
	int group = 0;
	while (*nFrom > 0) {
		if (done && from[*nFrom - 1].group != group) break;   // solo el mismo grupo
		Snapshot s = from[--(*nFrom)];
		Layer* L = layerById(s.layerId);
		if (!L) { free(s.px); continue; }   // la capa ya no existe
		pushSnap(to, nTo, L, s.group);
		memcpy(L->px, s.px, CW * CH * 4);
		free(s.px);
		uploadLayer(L);
		if (!done) active = L;
		unsaved = true;
		anyDrawn = true;
		done = true;
		group = s.group;
	}
	return done;
}

// Vacía una capa o todas; se deshace con un solo L.
static bool layerEmpty(Layer* L) {
	for (int i = 0; i < CW * CH; i++) if (L->px[i] & 0xFF) return false;
	return true;
}
static bool clearLayers(bool all) {
	bool any = false;
	for (int i = 0; i < nLayers; i++) if ((all || layers[i] == active) && !layerEmpty(layers[i])) { any = true; break; }
	if (!any) return false;
	int g = ++snapGroup;
	for (int i = 0; i < nLayers; i++) {
		Layer* L = layers[i];
		if ((!all && L != active) || layerEmpty(L)) continue;
		pushSnap(undoStack, &nUndo, L, g);
		memset(L->px, 0, CW * CH * 4);
		uploadLayer(L);
	}
	clearStack(redoStack, &nRedo);
	unsaved = true;
	return true;
}

static void dropSnapsOf(int id) {
	Snapshot* stacks[2] = { undoStack, redoStack };
	int* counts[2] = { &nUndo, &nRedo };
	for (int k = 0; k < 2; k++) {
		int w = 0;
		for (int i = 0; i < *counts[k]; i++) {
			if (stacks[k][i].layerId == id) free(stacks[k][i].px);
			else stacks[k][w++] = stacks[k][i];
		}
		*counts[k] = w;
	}
}

// ================================================================ pinceles
static void stamp(Layer* L, float cx, float cy, float r, u32 c, bool erase) {
	int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
	int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > CW - 1) x1 = CW - 1;
	if (y1 > CH - 1) y1 = CH - 1;
	float sr = (c >> 24) & 0xFF, sg = (c >> 16) & 0xFF, sb = (c >> 8) & 0xFF;
	float op = OPACITIES[opacityIdx];
	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
			float cov = r + 0.5f - sqrtf(dx * dx + dy * dy);
			if (cov <= 0) continue;
			if (cov > 1) cov = 1;
			int i = y * CW + x;
			u32 d;
			float sa;
			if (strokeBase) {
				// mezclar siempre sobre la capa original con la mayor cobertura del trazo
				u8 m = (u8)(cov * 255 + 0.5f);
				if (m <= strokeMask[i]) continue;
				strokeMask[i] = m;
				d = strokeBase[i];
				sa = m / 255.0f * op;
			} else {
				d = L->px[i];
				sa = cov * op;
			}
			float da = (d & 0xFF) / 255.0f;
			if (erase) {
				float na = da * (1 - sa);
				u32 a = (u32)(na * 255 + 0.5f);
				putPixel(L, x, y, a ? (d & 0xFFFFFF00) | a : 0);
				continue;
			}
			float oa = sa + da * (1 - sa);
			if (oa <= 0) continue;
			float dr = (d >> 24) & 0xFF, dg = (d >> 16) & 0xFF, db = (d >> 8) & 0xFF;
			float k = da * (1 - sa);
			u32 r8 = (u32)((sr * sa + dr * k) / oa + 0.5f);
			u32 g8 = (u32)((sg * sa + dg * k) / oa + 0.5f);
			u32 b8 = (u32)((sb * sa + db * k) / oa + 0.5f);
			u32 a8 = (u32)(oa * 255 + 0.5f);
			putPixel(L, x, y, (r8 << 24) | (g8 << 16) | (b8 << 8) | a8);
		}
	}
	L->dirty = true;
	anyDrawn = true;
}

static void strokeTo(Layer* L, float ax, float ay, float bx, float by) {
	float r = SIZES[sizeIdx];
	float dist = hypotf(bx - ax, by - ay);
	float step = r / 3.0f;
	if (step < 0.5f) step = 0.5f;
	int n = (int)(dist / step);
	for (int i = 1; i <= n; i++) {
		float t = (float)i / n;
		stamp(L, ax + (bx - ax) * t, ay + (by - ay) * t, r, color, tool == TOOL_ERASER);
	}
	if (n == 0) stamp(L, bx, by, r, color, tool == TOOL_ERASER);
}

static void beginStroke(Layer* L) {
	beginEdit(L);
	if (!strokeMask) strokeMask = malloc(CW * CH);
	strokeBase = (strokeMask && nUndo > 0 && undoStack[nUndo - 1].layerId == L->id) ? undoStack[nUndo - 1].px : NULL;
	if (strokeBase) memset(strokeMask, 0, CW * CH);
}

static void segment(Layer* L, float ax, float ay, float bx, float by) {
	stamp(L, ax, ay, SIZES[sizeIdx], color, tool == TOOL_ERASER);
	strokeTo(L, ax, ay, bx, by);
}

// Puntos del óvalo inscrito en el rectángulo a-b
#define OVAL_N 72
static void ovalPoint(float ax, float ay, float bx, float by, int k, float* x, float* y) {
	float t = k * 2.0f * (float)M_PI / OVAL_N;
	*x = (ax + bx) / 2 + (bx - ax) / 2 * cosf(t);
	*y = (ay + by) / 2 + (by - ay) / 2 * sinf(t);
}

static void commitShape(Layer* L, float ax, float ay, float bx, float by) {
	if (shape == SHAPE_LINE) segment(L, ax, ay, bx, by);
	else if (shape == SHAPE_RECT) {
		segment(L, ax, ay, bx, ay); segment(L, bx, ay, bx, by);
		segment(L, bx, by, ax, by); segment(L, ax, by, ax, ay);
	} else if (shape == SHAPE_OVAL) {
		float px, py, qx, qy;
		ovalPoint(ax, ay, bx, by, 0, &px, &py);
		for (int k = 1; k <= OVAL_N; k++) {
			ovalPoint(ax, ay, bx, by, k, &qx, &qy);
			segment(L, px, py, qx, qy);
			px = qx; py = qy;
		}
	}
}

static bool similar(u32 a, u32 b) {
	int aa = a & 0xFF, ba = b & 0xFF;
	if (aa < 24 && ba < 24) return true;          // ambos casi transparentes
	int dr = (int)(a >> 24) - (int)(b >> 24);
	int dg = (int)((a >> 16) & 0xFF) - (int)((b >> 16) & 0xFF);
	int db = (int)((a >> 8) & 0xFF) - (int)((b >> 8) & 0xFF);
	int da = aa - ba;
	return dr * dr + dg * dg + db * db + da * da < 48 * 48;
}

static void floodFill(Layer* L, int sx, int sy, u32 c) {
	if (sx < 0 || sy < 0 || sx >= CW || sy >= CH) return;
	u32 target = L->px[sy * CW + sx];
	u8* seen = calloc(CW * CH, 1);
	u32* stack = malloc(CW * CH * sizeof(u32));
	if (!seen || !stack) { free(seen); free(stack); return; }
	int sp = 0;
	stack[sp++] = (sy << 16) | sx;
	seen[sy * CW + sx] = 1;
	while (sp > 0) {
		u32 v = stack[--sp];
		int x = v & 0xFFFF, y = v >> 16;
		L->px[y * CW + x] = c;
		const int nx[4] = { x - 1, x + 1, x, x };
		const int ny[4] = { y, y, y - 1, y + 1 };
		for (int k = 0; k < 4; k++) {
			int X = nx[k], Y = ny[k];
			if (X < 0 || Y < 0 || X >= CW || Y >= CH) continue;
			int i = Y * CW + X;
			if (seen[i]) continue;
			seen[i] = 1;
			if (similar(L->px[i], target)) stack[sp++] = (Y << 16) | X;
			else if ((L->px[i] & 0xFF) < 255) {
				// Borde suave de una línea: pintarlo debajo para que no quede un halo
				u32 d = L->px[i];
				float da = (d & 0xFF) / 255.0f;
				float k2 = 1 - da;
				u32 r8 = (u32)(((d >> 24) & 0xFF) * da + ((c >> 24) & 0xFF) * k2);
				u32 g8 = (u32)(((d >> 16) & 0xFF) * da + ((c >> 16) & 0xFF) * k2);
				u32 b8 = (u32)(((d >> 8) & 0xFF) * da + ((c >> 8) & 0xFF) * k2);
				L->px[i] = (r8 << 24) | (g8 << 16) | (b8 << 8) | 0xFF;
			}
		}
	}
	free(seen);
	free(stack);
	uploadLayer(L);
	anyDrawn = true;
}

// ================================================================ capas: operaciones
static void addLayer(void) {
	if (nLayers >= MAX_LAYERS) { showToast(T(S_MAX_LAYERS)); return; }
	int d = active ? active->depth + 1 : 0;
	if (d > MAX_DEPTH) d = MAX_DEPTH;
	Layer* L = newLayer(d);
	if (!L) { showToast(T(S_NO_MEMORY)); return; }
	layers[nLayers++] = L;
	sortLayers();
	active = L;
	unsaved = true;
}

static void deleteActive(void) {
	if (nLayers <= 1) { showToast(T(S_KEEP_ONE)); return; }
	int i = activeIndex();
	dropSnapsOf(active->id);
	freeLayer(active);
	memmove(&layers[i], &layers[i + 1], (nLayers - i - 1) * sizeof(Layer*));
	nLayers--;
	active = layers[i > 0 ? i - 1 : 0];
	unsaved = true;
	showToast(T(S_LAYER_DELETED));
}

static void changeDepth(int delta) {
	int d = active->depth + delta;
	if (d < MIN_DEPTH || d > MAX_DEPTH) return;
	active->depth = d;
	sortLayers();
	unsaved = true;
}

static void resetDrawing(void) {
	for (int i = 0; i < nLayers; i++) freeLayer(layers[i]);
	nLayers = 0;
	clearStack(undoStack, &nUndo);
	clearStack(redoStack, &nRedo);
	nextLayerId = 1;
	layers[nLayers++] = newLayer(-3);
	layers[nLayers++] = newLayer(0);
	layers[nLayers++] = newLayer(3);
	active = layers[1];
	anyDrawn = false;
	unsaved = false;
	curId = 0;
	curRemixOf = 0;
	curRemixBy[0] = 0;
}

// ================================================================ guardar / cargar
static u8* makeThumb(void);   // gallery.inc

static void minePath(char* out, size_t sz, int id, const char* ext) { snprintf(out, sz, MINE_DIR "/%04d.%s", id, ext); }

static void ensureDirs(void) {
	mkdir("sdmc:/3ds", 0777);
	mkdir(SAVE_DIR, 0777);
	mkdir(MINE_DIR, 0777);
}

static bool fileExists(const char* p) { struct stat st; return stat(p, &st) == 0; }

static int nextDrawingId(void) {
	char p[64];
	int id = 1;
	for (;; id++) { minePath(p, sizeof(p), id, "d3d"); if (!fileExists(p)) return id; }
}

static bool writeDrawingFile(const char* path) {
	FILE* f = fopen(path, "wb");
	if (!f) return false;
	u8 hdr[8] = { 'D', '3', 'D', '1', (u8)nLayers, (u8)paper, (u8)activeIndex(), 0 };
	bool ok = fwrite(hdr, 1, 8, f) == 8;
	for (int i = 0; ok && i < nLayers; i++) {
		u8 meta[4] = { (u8)layers[i]->depth, layers[i]->visible, 0, 0 };
		ok = fwrite(meta, 1, 4, f) == 4 && fwrite(layers[i]->px, 4, CW * CH, f) == CW * CH;
	}
	fclose(f);
	return ok;
}

static void writeInfo(int id, int remixOf, const char* remixBy) {
	char p[64];
	minePath(p, sizeof(p), id, "inf");
	if (!remixOf) { remove(p); return; }
	FILE* f = fopen(p, "w");
	if (!f) return;
	fprintf(f, "remix=%d\nremixautor=%s\n", remixOf, remixBy);
	fclose(f);
}

static void readInfo(int id, int* remixOf, char* remixBy, size_t sz) {
	char p[64], line[96];
	*remixOf = 0;
	remixBy[0] = 0;
	minePath(p, sizeof(p), id, "inf");
	FILE* f = fopen(p, "r");
	if (!f) return;
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (!strncmp(line, "remix=", 6)) *remixOf = atoi(line + 6);
		else if (!strncmp(line, "remixautor=", 11)) snprintf(remixBy, sz, "%s", line + 11);
	}
	fclose(f);
}

static void writeThumbFile(int id) {
	char p[64];
	minePath(p, sizeof(p), id, "thm");
	u8* t = makeThumb();
	if (!t) return;
	FILE* f = fopen(p, "wb");
	if (f) { fwrite(t, 1, THUMB_W * THUMB_H * 4, f); fclose(f); }
	free(t);
}

static bool saveDrawing(void) {
	ensureDirs();
	if (!curId) curId = nextDrawingId();
	char p[64];
	minePath(p, sizeof(p), curId, "d3d");
	bool ok = writeDrawingFile(p);
	if (ok) {
		writeThumbFile(curId);
		writeInfo(curId, curRemixOf, curRemixBy);
		unsaved = false;
		saveSettings();
	}
	return ok;
}

// Guardar solo si hay algo que no está ya en la SD
static void saveIfNeeded(void) { if (anyDrawn && (unsaved || !curId)) saveDrawing(); }

static bool loadDrawingFile(const char* path) {
	FILE* f = fopen(path, "rb");
	if (!f) return false;
	u8 hdr[8];
	if (fread(hdr, 1, 8, f) != 8 || memcmp(hdr, "D3D1", 4) != 0 || hdr[4] < 1 || hdr[4] > MAX_LAYERS) { fclose(f); return false; }
	for (int i = 0; i < nLayers; i++) freeLayer(layers[i]);
	nLayers = 0;
	nextLayerId = 1;
	clearStack(undoStack, &nUndo);
	clearStack(redoStack, &nRedo);
	paper = hdr[5] < NUM_PAPERS ? hdr[5] : 0;
	bool ok = true;
	for (int i = 0; i < hdr[4]; i++) {
		u8 meta[4];
		Layer* L = newLayer(0);
		if (!L || fread(meta, 1, 4, f) != 4 || fread(L->px, 4, CW * CH, f) != CW * CH) { if (L) freeLayer(L); ok = false; break; }
		L->depth = (s8)meta[0];
		L->visible = meta[1];
		uploadLayer(L);
		layers[nLayers++] = L;
	}
	fclose(f);
	if (nLayers == 0) { resetDrawing(); return false; }
	sortLayers();
	active = layers[hdr[6] < nLayers ? hdr[6] : 0];
	anyDrawn = true;
	unsaved = false;
	return ok;
}

static bool loadDrawingId(int id) {
	char p[64];
	minePath(p, sizeof(p), id, "d3d");
	if (!loadDrawingFile(p)) return false;
	curId = id;
	readInfo(id, &curRemixOf, curRemixBy, sizeof(curRemixBy));
	saveSettings();
	return true;
}

// Versiones anteriores guardaban un único dibujo: pasa a ser el dibujo 1
static void migrateOldSave(void) {
	if (!fileExists(SAVE_FILE)) return;
	ensureDirs();
	int id = nextDrawingId();
	char p[64];
	minePath(p, sizeof(p), id, "d3d");
	if (rename(SAVE_FILE, p) == 0) curId = id;
}

// ================================================================ estilo
// Paleta clara, al estilo de las apps del sistema de la 3DS
#define C_TEXT      C2D_Color32(0x3C, 0x3C, 0x44, 0xFF)
#define C_TEXT2     C2D_Color32(0x86, 0x88, 0x92, 0xFF)
#define C_WHITE     C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF)
#define C_BTN_T     C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF)
#define C_BTN_B     C2D_Color32(0xE2, 0xE3, 0xE8, 0xFF)
#define C_BTN_LINE  C2D_Color32(0xB4, 0xB6, 0xBE, 0xFF)
#define C_SEL_T     C2D_Color32(0x8F, 0xD6, 0xFA, 0xFF)
#define C_SEL_B     C2D_Color32(0x2B, 0x9E, 0xE0, 0xFF)
#define C_SEL_LINE  C2D_Color32(0x1A, 0x7F, 0xBE, 0xFF)
#define C_BAR_T     C2D_Color32(0xF6, 0xF6, 0xF8, 0xFF)
#define C_BAR_B     C2D_Color32(0xD3, 0xD5, 0xDC, 0xFF)
#define C_HEAD_T    C2D_Color32(0xB8, 0xE4, 0xFB, 0xFF)
#define C_HEAD_B    C2D_Color32(0x7C, 0xC6, 0xF2, 0xFF)
#define C_PANEL     C2D_Color32(0xF4, 0xF5, 0xF7, 0xFF)
#define C_ROW       C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF)
#define C_ROW_SEL   C2D_Color32(0xD8, 0xF0, 0xFD, 0xFF)
#define C_SHADOW    C2D_Color32(0x00, 0x00, 0x00, 0x38)
#define C_NOSHADOW  C2D_Color32(0x00, 0x00, 0x00, 0x00)
#define C_DIMMER    C2D_Color32(0x10, 0x14, 0x20, 0x70)

static C2D_SpriteSheet iconSheet;
static touchPosition touchNow;
static bool touching = false;

// ---------------------------------------------------------------- sonidos de interfaz
static bool ndspOk = false;
enum { SND_TICK, SND_OPEN, SND_CLOSE, SND_ERROR, SND_COUNT };
static ndspWaveBuf sndBuf[SND_COUNT];
static s16* sndData[SND_COUNT];
#define SND_RATE 22050

static void makeSound(int id, float f0, float f1, float dur, float vol) {
	int n = (int)(SND_RATE * dur);
	sndData[id] = linearAlloc(n * sizeof(s16));
	if (!sndData[id]) return;
	float ph = 0;
	for (int i = 0; i < n; i++) {
		float t = (float)i / n;
		float f = f0 + (f1 - f0) * t;
		ph += 2 * M_PI * f / SND_RATE;
		float env = (t < 0.08f ? t / 0.08f : 1.0f) * powf(1 - t, 2.2f);
		sndData[id][i] = (s16)(sinf(ph) * env * vol * 32767);
	}
	DSP_FlushDataCache(sndData[id], n * sizeof(s16));
	memset(&sndBuf[id], 0, sizeof(ndspWaveBuf));
	sndBuf[id].data_vaddr = sndData[id];
	sndBuf[id].nsamples = n;
}

static void soundInit(void) {
	if (R_FAILED(ndspInit())) return;
	ndspOk = true;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	for (int ch = 0; ch < 2; ch++) {
		ndspChnReset(ch);
		ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
		ndspChnSetRate(ch, SND_RATE);
		ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
		float mix[12] = { 0 };
		mix[0] = mix[1] = 0.8f;
		ndspChnSetMix(ch, mix);
	}
	makeSound(SND_TICK, 1900, 1500, 0.035f, 0.35f);
	makeSound(SND_OPEN, 700, 1300, 0.09f, 0.30f);
	makeSound(SND_CLOSE, 1200, 650, 0.08f, 0.28f);
	makeSound(SND_ERROR, 320, 260, 0.14f, 0.32f);
}

static void play(int id) {
	if (!ndspOk || !sndData[id]) return;
	static int ch = 0;
	ch ^= 1;
	ndspChnWaveBufClear(ch);
	sndBuf[id].status = NDSP_WBUF_FREE;
	ndspChnWaveBufAdd(ch, &sndBuf[id]);
}

static void soundExit(void) {
	if (!ndspOk) return;
	ndspExit();
	for (int i = 0; i < SND_COUNT; i++) if (sndData[i]) linearFree(sndData[i]);
}

static void errorToast(const char* m) { showToast(m); play(SND_ERROR); }

// ---------------------------------------------------------------- primitivas
static float textWidth(const char* s, float sc) {
	C2D_Text t;
	C2D_TextBufClear(measBuf);
	C2D_TextParse(&t, measBuf, s);
	float w = 0;
	C2D_TextGetDimensions(&t, sc, sc, &w, NULL);
	return w;
}

static void drawText(const char* s, float x, float y, float sc, u32 col, u32 flags) {
	C2D_Text t;
	C2D_TextParse(&t, textBuf, s);
	C2D_DrawText(&t, C2D_WithColor | flags, x, y, 0.5f, sc, sc, col);
}

// Como drawText, pero si el texto (según el idioma) no cabe en maxW, lo encoge
static void drawTextFit(const char* s, float x, float y, float sc, float maxW, u32 col, u32 flags) {
	float w = textWidth(s, sc);
	float s2 = sc;
	if (w > maxW && w > 0) {
		s2 = sc * maxW / w;
		if (s2 < sc * 0.55f) s2 = sc * 0.55f;
		y += (sc - s2) * 15.0f;     // mantener el texto centrado en vertical
	}
	drawText(s, x, y, s2, col, flags);
}

static u32 lerpCol(u32 a, u32 b, float t) {
	u32 out = 0;
	for (int s = 0; s < 32; s += 8) {
		float va = (a >> s) & 0xFF, vb = (b >> s) & 0xFF;
		out |= ((u32)(va + (vb - va) * t + 0.5f) & 0xFF) << s;
	}
	return out;
}

// Rectángulo redondeado con degradado vertical (opaco: sin solapes visibles)
static void rrect(float x, float y, float w, float h, float r, u32 top, u32 bot) {
	if (r * 2 > h) r = h / 2;
	if (r * 2 > w) r = w / 2;
	u32 c0 = lerpCol(top, bot, r / h), c1 = lerpCol(top, bot, (h - r) / h);
	C2D_DrawRectangle(x + r, y, 0.5f, w - 2 * r, h, top, top, bot, bot);
	C2D_DrawRectangle(x, y + r, 0.5f, r, h - 2 * r, c0, c0, c1, c1);
	C2D_DrawRectangle(x + w - r, y + r, 0.5f, r, h - 2 * r, c0, c0, c1, c1);
	C2D_DrawCircleSolid(x + r, y + r, 0.5f, r, c0);
	C2D_DrawCircleSolid(x + w - r, y + r, 0.5f, r, c0);
	C2D_DrawCircleSolid(x + r, y + h - r, 0.5f, r, c1);
	C2D_DrawCircleSolid(x + w - r, y + h - r, 0.5f, r, c1);
}

// Borde de 1px + relleno: da el aspecto de botón "físico"
static void rrectBordered(float x, float y, float w, float h, float r, u32 line, u32 top, u32 bot) {
	rrect(x, y, w, h, r, line, line);
	rrect(x + 1, y + 1, w - 2, h - 2, r - 1, top, bot);
}

// Sombra suave debajo (una franja en degradado, sin solapes)
static void shadowUnder(float x, float y, float w, float h, float r) {
	C2D_DrawRectangle(x + r * 0.6f, y + h, 0.5f, w - r * 1.2f, 4, C_SHADOW, C_SHADOW, C_NOSHADOW, C_NOSHADOW);
}

static void drawIcon(int idx, float cx, float cy, float size) {
	C2D_Image img = C2D_SpriteSheetGetImage(iconSheet, idx);
	float s = size / 32.0f;
	C2D_DrawImageAt(img, cx - size / 2, cy - size / 2, 0.5f, NULL, s, s);
}

static void drawIconTinted(int idx, float cx, float cy, float size, float alpha) {
	C2D_Image img = C2D_SpriteSheetGetImage(iconSheet, idx);
	C2D_ImageTint t;
	C2D_AlphaImageTint(&t, alpha);
	float s = size / 32.0f;
	C2D_DrawImageAt(img, cx - size / 2, cy - size / 2, 0.5f, &t, s, s);
}

typedef struct { float x, y, w, h; } Rect;
static bool hit(Rect r, int px, int py) { return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h; }
static bool pressed(Rect r) { return touching && hit(r, touchNow.px, touchNow.py); }

// Botón genérico: icono (opcional) + texto
static void button(Rect r, int icon, const char* label, bool selected, float padRight) {
	bool p = pressed(r);
	float oy = p ? 1 : 0;
	if (!p) shadowUnder(r.x, r.y, r.w, r.h, 8);
	if (selected) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_SEL_LINE, C_SEL_T, C_SEL_B);
	else if (p) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_BTN_LINE, C_BTN_B, C_BTN_T);
	else rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_BTN_LINE, C_BTN_T, C_BTN_B);
	float tx = r.x + r.w / 2;
	u32 flags = C2D_AlignCenter;
	if (icon >= 0) {
		drawIcon(icon, r.x + 6 + 12, r.y + r.h / 2 + oy, 24);
		tx = r.x + 34;
		flags = 0;
	}
	drawTextFit(label, tx, r.y + r.h / 2 - 8 + oy, 0.48f, (icon >= 0 ? r.w - 38 : r.w - 10) - padRight, selected ? C_WHITE : C_TEXT, flags);
}

// Ventana con barra de título, al estilo del sistema
static Rect panelRect = { 8, 6, 304, 182 };

static void panel(const char* title, int icon) {
	C2D_DrawRectSolid(0, 0, 0.5f, BOT_W, VIEW_H, C_DIMMER);
	Rect p = panelRect;
	shadowUnder(p.x, p.y, p.w, p.h, 10);
	rrect(p.x, p.y, p.w, p.h, 10, C_BTN_LINE, C_BTN_LINE);
	rrect(p.x + 1, p.y + 1, p.w - 2, p.h - 2, 9, C_PANEL, C_PANEL);
	rrect(p.x + 1, p.y + 1, p.w - 2, 26, 9, C_HEAD_T, C_HEAD_B);
	{ u32 m = lerpCol(C_HEAD_T, C_HEAD_B, 9.0f / 26); C2D_DrawRectangle(p.x + 1, p.y + 10, 0.5f, p.w - 2, 17, m, m, C_HEAD_B, C_HEAD_B); }
	C2D_DrawRectSolid(p.x + 1, p.y + 27, 0.5f, p.w - 2, 1, C2D_Color32(0x5E, 0xAE, 0xDF, 0xFF));
	drawIcon(icon, p.x + 16, p.y + 14, 20);
	drawTextFit(title, p.x + 30, p.y + 6, 0.5f, p.w - 130, C_TEXT, 0);
}

static Rect panelClose(void) { Rect r = { panelRect.x + panelRect.w - 30, panelRect.y + 2, 26, 24 }; return r; }
static void drawPanelClose(void) {
	Rect r = panelClose();
	drawIcon(icons_check_idx, r.x + r.w / 2, r.y + r.h / 2 + (pressed(r) ? 1 : 0), 22);
}

// ================================================================ zoom
static float viewS(void) { return ZOOMS[zoomIdx]; }

static void clampView(void) {
	float s = viewS();
	float mx = CW - BOT_W / s, my = CH - VIEW_H / s;
	if (mx < 0) mx = 0;
	if (my < 0) my = 0;
	if (viewOX < 0) viewOX = 0;
	if (viewOY < 0) viewOY = 0;
	if (viewOX > mx) viewOX = mx;
	if (viewOY > my) viewOY = my;
}

// Cambiar el zoom manteniendo el centro de lo que se ve
static void setZoom(int z) {
	if (z < 0 || z > 2 || z == zoomIdx) return;
	float s0 = viewS();
	float cx = viewOX + BOT_W / 2 / s0, cy = viewOY + VIEW_H / 2 / s0;
	zoomIdx = z;
	float s = viewS();
	viewOX = cx - BOT_W / 2 / s;
	viewOY = cy - VIEW_H / 2 / s;
	clampView();
}

static Rect zoomBtn(void) { Rect r = { BOT_W - 40, 4, 36, 20 }; return r; }

// Dibujo de una forma con líneas de citro2d (para iconos y vista previa)
static void drawShapeGlyph(int sh, float ax, float ay, float bx, float by, u32 col, float th) {
	if (sh == SHAPE_LINE) C2D_DrawLine(ax, ay, col, bx, by, col, th, 0.5f);
	else if (sh == SHAPE_RECT) {
		C2D_DrawLine(ax, ay, col, bx, ay, col, th, 0.5f); C2D_DrawLine(bx, ay, col, bx, by, col, th, 0.5f);
		C2D_DrawLine(bx, by, col, ax, by, col, th, 0.5f); C2D_DrawLine(ax, by, col, ax, ay, col, th, 0.5f);
		for (int k = 0; k < 4; k++) {
			float x = k & 1 ? bx : ax, y = k & 2 ? by : ay;
			C2D_DrawCircleSolid(x, y, 0.5f, th / 2, col);
		}
	} else if (sh == SHAPE_OVAL) {
		float px, py, qx, qy;
		ovalPoint(ax, ay, bx, by, 0, &px, &py);
		for (int k = 1; k <= OVAL_N; k += 2) {
			ovalPoint(ax, ay, bx, by, k + 1 > OVAL_N ? OVAL_N : k + 1, &qx, &qy);
			C2D_DrawLine(px, py, col, qx, qy, col, th, 0.5f);
			C2D_DrawCircleSolid(qx, qy, 0.5f, th / 2, col);
			px = qx; py = qy;
		}
	} else {
		// trazo libre: una curva en S
		float w = bx - ax, h = by - ay, px = ax, py = ay + h * 0.7f;
		for (int k = 1; k <= 12; k++) {
			float t = k / 12.0f;
			float qx = ax + w * t, qy = ay + h * (0.5f - 0.35f * sinf(t * 2 * (float)M_PI));
			C2D_DrawLine(px, py, col, qx, qy, col, th, 0.5f);
			px = qx; py = qy;
		}
	}
}

// Forma que se está arrastrando (aún no pintada en la capa)
static bool shapeDragging = false;
static float shapeAX, shapeAY, shapeBX, shapeBY;

static void drawShapePreview(float ox, float oy, float sc) {
	if (!shapeDragging) return;
	u32 col = tool == TOOL_ERASER ? C2D_Color32(0x90, 0x90, 0x98, 0xA0) : rgbaToC2D(color, (u8)(255 * OPACITIES[opacityIdx]));
	float th = SIZES[sizeIdx] * 2 * sc;
	if (th < 1) th = 1;
	drawShapeGlyph(shape, (shapeAX - ox) * sc, (shapeAY - oy) * sc, (shapeBX - ox) * sc, (shapeBY - oy) * sc, col, th);
}

// ================================================================ barra de herramientas
#define NUM_TOOLS 9
static Rect toolRect(int i) { Rect r = { 1.5f + i * 35.2f, BAR_Y, 34, 42 }; return r; }
static const StrId TOOL_LABELS[NUM_TOOLS] = { S_T_PEN, S_T_ERASER, S_T_FILL, S_T_COLOR, S_T_SIZE, S_T_LAYERS, S_T_UNDO, S_T_CLEAR, S_T_MENU };
static const int TOOL_ICONS[NUM_TOOLS] = { icons_pencil_idx, icons_eraser_idx, icons_bucket_idx, icons_palette_idx,
                                           icons_size_idx, icons_layers_idx, icons_undo_idx, icons_trash_idx, icons_menu_idx };

static void drawToolbar(void) {
	C2D_DrawRectangle(0, VIEW_H, 0.5f, BOT_W, 240 - VIEW_H, C_BAR_T, C_BAR_T, C_BAR_B, C_BAR_B);
	C2D_DrawRectSolid(0, VIEW_H, 0.5f, BOT_W, 1, C2D_Color32(0xA8, 0xAA, 0xB2, 0xFF));
	C2D_DrawRectSolid(0, VIEW_H + 1, 0.5f, BOT_W, 1, C_WHITE);
	for (int i = 0; i < NUM_TOOLS; i++) {
		Rect r = toolRect(i);
		bool sel = (i == 0 && tool == TOOL_PEN) || (i == 1 && tool == TOOL_ERASER) || (i == 2 && tool == TOOL_FILL) ||
		           (i == 3 && overlay == OV_COLORS) || (i == 4 && overlay == OV_SIZES) ||
		           (i == 5 && overlay == OV_LAYERS) || (i == 7 && confirming(CONFIRM_ALL)) || (i == 8 && overlay == OV_MENU);
		bool p = pressed(r);
		float oy = p ? 1 : 0;
		if (sel) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_SEL_LINE, C_SEL_T, C_SEL_B);
		else if (p) rrectBordered(r.x, r.y + oy, r.w, r.h, 8, C_BTN_LINE, C_BTN_B, C_BTN_T);
		float cx = r.x + r.w / 2, cy = r.y + 15 + oy;
		if (i == 4) {
			// vista previa del pincel: grosor, forma y opacidad
			u8 a = (u8)(255 * OPACITIES[opacityIdx]);
			if (shape != SHAPE_FREE) {
				drawShapeGlyph(shape, cx - 9, cy - 7, cx + 9, cy + 7, C2D_Color32(0x46, 0x46, 0x4E, a), 2.5f);
			} else {
				float rr = SIZES[sizeIdx] * VIEW_S;
				if (rr < 1.3f) rr = 1.3f;
				if (rr > 10) rr = 10;
				C2D_DrawCircleSolid(cx, cy, 0.5f, rr + 1, C_WHITE);
				C2D_DrawCircleSolid(cx, cy, 0.5f, rr, C2D_Color32(0x46, 0x46, 0x4E, a));
			}
		} else {
			drawIcon(TOOL_ICONS[i], cx, cy, 24);
		}
		if (i == 3) {
			// color actual como insignia
			C2D_DrawCircleSolid(cx + 9, cy + 7, 0.5f, 6, C2D_Color32(0x3A, 0x3A, 0x40, 0xFF));
			C2D_DrawCircleSolid(cx + 9, cy + 7, 0.5f, 5, C_WHITE);
			C2D_DrawCircleSolid(cx + 9, cy + 7, 0.5f, 4, rgbaToC2D(color, 0xFF));
		}
		if (i == 6 && nUndo == 0) {
			// atenuar si no hay nada que deshacer
			C2D_DrawRectSolid(r.x + 4, r.y + 3, 0.5f, r.w - 8, 26, C2D_Color32(0xEA, 0xEB, 0xEF, 0x99));
		}
		drawTextFit(T(TOOL_LABELS[i]), cx, r.y + 29 + oy, 0.34f, r.w - 1, sel ? C_WHITE : C_TEXT, C2D_AlignCenter);
	}
}

// ================================================================ paneles
static Rect colorCell(int i) { Rect r = { 22 + (i % 8) * 35, 42 + (i / 8) * 35, 30, 30 }; return r; }

static void drawColorsPanel(void) {
	panel(T(S_T_COLOR), icons_palette_idx);
	drawPanelClose();
	for (int i = 0; i < 32; i++) {
		Rect r = colorCell(i);
		bool sel = PALETTE[i] == color;
		if (sel) rrect(r.x - 3, r.y - 3, r.w + 6, r.h + 6, 9, C_SEL_B, C_SEL_B);
		else shadowUnder(r.x, r.y - 2, r.w, r.h, 6);
		rrect(r.x, r.y, r.w, r.h, 7, C2D_Color32(0xC8, 0xCA, 0xD0, 0xFF), C2D_Color32(0xA8, 0xAA, 0xB2, 0xFF));
		rrect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 5, rgbaToC2D(PALETTE[i], 0xFF), rgbaToC2D(PALETTE[i], 0xFF));
		// brillo suave arriba, como un botón de cristal
		C2D_DrawRectangle(r.x + 4, r.y + 3, 0.5f, r.w - 8, 8,
		                  C2D_Color32(0xFF, 0xFF, 0xFF, 0x50), C2D_Color32(0xFF, 0xFF, 0xFF, 0x50),
		                  C2D_Color32(0xFF, 0xFF, 0xFF, 0x00), C2D_Color32(0xFF, 0xFF, 0xFF, 0x00));
	}
}

static Rect sizeCell(int i) { Rect r = { 20 + i * 48, 36, 42, 52 }; return r; }
static Rect shapeCell(int i) { Rect r = { 20 + i * 71, 106, 64, 30 }; return r; }
static Rect opCell(int i) { Rect r = { 20 + i * 71, 154, 64, 28 }; return r; }

static void cellBg(Rect r, bool sel) {
	bool p = pressed(r);
	if (!p) shadowUnder(r.x, r.y, r.w, r.h, 8);
	if (sel) rrectBordered(r.x, r.y + p, r.w, r.h, 8, C_SEL_LINE, C_SEL_T, C_SEL_B);
	else rrectBordered(r.x, r.y + p, r.w, r.h, 8, C_BTN_LINE, C_BTN_T, C_BTN_B);
}

static void drawSizesPanel(void) {
	panel(T(S_BRUSH), icons_size_idx);
	drawPanelClose();
	char buf[16];
	u32 ink = C2D_Color32(0x46, 0x46, 0x4E, 0xFF);
	for (int i = 0; i < 6; i++) {
		Rect r = sizeCell(i);
		bool sel = i == sizeIdx, p = pressed(r);
		cellBg(r, sel);
		float rr = SIZES[i];
		if (rr < 1.3f) rr = 1.3f;
		C2D_DrawCircleSolid(r.x + r.w / 2, r.y + 20 + p, 0.5f, rr, sel ? C_WHITE : ink);
		snprintf(buf, sizeof(buf), "%d", (int)(SIZES[i] * 2 + 0.5f));
		drawText(buf, r.x + r.w / 2, r.y + 35 + p, 0.4f, sel ? C_WHITE : C_TEXT2, C2D_AlignCenter);
	}
	drawText(T(S_SHAPE), 22, 91, 0.4f, C_TEXT2, 0);
	for (int i = 0; i < NUM_SHAPES; i++) {
		Rect r = shapeCell(i);
		bool sel = i == shape, p = pressed(r);
		cellBg(r, sel);
		drawShapeGlyph(i, r.x + 20, r.y + 7 + p, r.x + r.w - 20, r.y + r.h - 7 + p, sel ? C_WHITE : ink, 2.5f);
	}
	drawText(T(S_OPACITY), 22, 139, 0.4f, C_TEXT2, 0);
	for (int i = 0; i < 4; i++) {
		Rect r = opCell(i);
		bool sel = i == opacityIdx, p = pressed(r);
		cellBg(r, sel);
		C2D_DrawCircleSolid(r.x + 14, r.y + r.h / 2 + p, 0.5f, 7, C_WHITE);
		C2D_DrawCircleSolid(r.x + 14, r.y + r.h / 2 + p, 0.5f, 6, rgbaToC2D(color, (u8)(255 * OPACITIES[i])));
		snprintf(buf, sizeof(buf), "%d%%", (int)(OPACITIES[i] * 100));
		drawText(buf, r.x + 40, r.y + 6 + p, 0.42f, sel ? C_WHITE : C_TEXT, C2D_AlignCenter);
	}
}

// ---------------------------------------------------------------- capas
#define LROW_H 23
static Rect layerRow(int row) { Rect r = { 16, 38 + row * (LROW_H + 2), 288, LROW_H }; return r; }
static Rect layerEye(int row) { Rect r = layerRow(row); r.w = 26; return r; }
static Rect layerMinus(int row) { Rect r = layerRow(row); r.x = r.x + r.w - 52; r.w = 26; return r; }
static Rect layerPlus(int row) { Rect r = layerRow(row); r.x = r.x + r.w - 26; r.w = 26; return r; }
static Rect btnNew(void) { Rect r = { panelRect.x + panelRect.w - 92, panelRect.y + 2, 30, 24 }; return r; }
static Rect btnDel(void) { Rect r = { panelRect.x + panelRect.w - 62, panelRect.y + 2, 30, 24 }; return r; }
static Rect btnClear(void) { Rect r = { panelRect.x + panelRect.w - 122, panelRect.y + 2, 30, 24 }; return r; }

static void drawLayersPanel(void) {
	panel(T(S_T_LAYERS), icons_layers_idx);
	drawPanelClose();
	Rect n = btnNew(), d = btnDel(), c = btnClear();
	if (confirming(CONFIRM_LAYER)) rrect(c.x, c.y, c.w, c.h, 6, C_ROW_SEL, C_ROW_SEL);
	drawIcon(icons_eraser_idx, c.x + c.w / 2, c.y + c.h / 2 + pressed(c), 20);
	drawIcon(icons_plus_idx, n.x + n.w / 2, n.y + n.h / 2 + pressed(n), 20);
	drawIcon(icons_trash_idx, d.x + d.w / 2, d.y + d.h / 2 + pressed(d), 20);
	drawText(T(S_NEAR), panelRect.x + panelRect.w - 12, 30, 0.34f, C_TEXT2, C2D_AlignRight);

	char buf[32];
	C2D_ImageTint hiddenTint;
	C2D_AlphaImageTint(&hiddenTint, 0.3f);
	for (int row = 0; row < nLayers; row++) {
		Layer* L = layers[nLayers - 1 - row];
		Rect r = layerRow(row);
		bool sel = L == active;
		rrectBordered(r.x, r.y, r.w, r.h, 6, sel ? C_SEL_B : C2D_Color32(0xD4, 0xD6, 0xDC, 0xFF), sel ? C_ROW_SEL : C_ROW, sel ? C_ROW_SEL : C_ROW);

		// ojo
		Rect e = layerEye(row);
		drawIcon(L->visible ? icons_eye_idx : icons_eyeoff_idx, e.x + e.w / 2 + 2, e.y + e.h / 2, 18);

		// miniatura sobre el papel
		float tx = r.x + 30, ty = r.y + 2, tw = CW * 0.0792f, th = CH * 0.0792f;   // 31.7 x 19
		C2D_DrawRectSolid(tx - 1, ty - 1, 0.5f, tw + 2, th + 2, C2D_Color32(0xB4, 0xB6, 0xBE, 0xFF));
		C2D_DrawRectSolid(tx, ty, 0.5f, tw, th, rgbaToC2D(PAPERS[paper].rgba, 0xFF));
		C2D_DrawImageAt(L->img, tx, ty, 0.5f, L->visible ? NULL : &hiddenTint, 0.0792f, 0.0792f);

		snprintf(buf, sizeof(buf), T(S_LAYER_N), L->id);
		drawTextFit(buf, r.x + 68, r.y + 4, 0.44f, 58, C_TEXT, 0);

		// regla de profundidad
		float bx = r.x + 128, bw = 84, by = r.y + 12;
		C2D_DrawRectSolid(bx, by - 1, 0.5f, bw, 2, C2D_Color32(0xC4, 0xC6, 0xCE, 0xFF));
		for (int k = MIN_DEPTH; k <= MAX_DEPTH; k++) {
			float kx = bx + (k - MIN_DEPTH) * bw / (MAX_DEPTH - MIN_DEPTH);
			C2D_DrawRectSolid(kx - 0.5f, by - (k == 0 ? 5 : 3), 0.5f, 1, k == 0 ? 10 : 6, C2D_Color32(0xB0, 0xB2, 0xBA, 0xFF));
		}
		float px = bx + (L->depth - MIN_DEPTH) * bw / (MAX_DEPTH - MIN_DEPTH);
		C2D_DrawCircleSolid(px, by, 0.5f, 5.5f, C_SEL_LINE);
		C2D_DrawCircleSolid(px, by, 0.5f, 4.2f, sel ? C_SEL_T : C_WHITE);
		snprintf(buf, sizeof(buf), "%+d", L->depth);
		drawText(buf, bx + bw + 6, r.y + 5, 0.4f, C_TEXT2, 0);

		Rect m = layerMinus(row), p = layerPlus(row);
		drawIconTinted(icons_minus_idx, m.x + m.w / 2, m.y + m.h / 2 + pressed(m), 18, L->depth > MIN_DEPTH ? 1.0f : 0.3f);
		drawIconTinted(icons_plus_idx, p.x + p.w / 2, p.y + p.h / 2 + pressed(p), 18, L->depth < MAX_DEPTH ? 1.0f : 0.3f);
	}
	if (nLayers < MAX_LAYERS) drawText(T(S_FAR), panelRect.x + panelRect.w - 12, layerRow(nLayers).y, 0.34f, C_TEXT2, C2D_AlignRight);
}

// ---------------------------------------------------------------- menú
#define MENU_N 6
#define MENU2_N 6
static Rect menuBtn(int i) { Rect r = { 18, 35 + i * 25, 136, 23 }; return r; }
static Rect menu2Btn(int i) { Rect r = { 162, 35 + i * 25, 140, 23 }; return r; }
static const int MENU_ICONS[MENU_N] = { icons_save_idx, icons_paper_idx, icons_newdoc_idx, icons_upload_idx, icons_globe_idx, icons_exit_idx };
static const int MENU2_ICONS[MENU2_N] = { icons_save_idx, icons_camera_idx, icons_depth_idx, icons_key_idx, icons_help_idx, icons_trash_idx };

static void drawMenuPanel(void) {
	panel(T(S_T_MENU), icons_menu_idx);
	drawPanelClose();
	char buf[64];
	for (int i = 0; i < MENU_N; i++) {
		const char* l = i == 0 ? T(S_SAVE) : i == 1 ? buf : i == 2 ? T(S_MY_DRAWINGS) :
		                i == 3 ? T(S_PUBLISH) : i == 4 ? "Sketch Plaza" : T(S_EXIT);
		if (i == 1) snprintf(buf, sizeof(buf), T(S_PAPER_FMT), T(S_PAPER0 + paper));
		button(menuBtn(i), MENU_ICONS[i], l, false, i == 1 ? 18 : 2);  // el papel deja sitio a su círculo
		if (i == 1) {
			Rect r = menuBtn(i);
			C2D_DrawCircleSolid(r.x + r.w - 12, r.y + r.h / 2, 0.5f, 6, C_BTN_LINE);
			C2D_DrawCircleSolid(r.x + r.w - 12, r.y + r.h / 2, 0.5f, 5, rgbaToC2D(PAPERS[paper].rgba, 0xFF));
		}
	}
	bool sure = confirming(CONFIRM_ALL);
	const StrId l2[MENU2_N] = { S_EXPORT, S_CAMERA, wiggleOn ? S_WIGGLE_ON : S_WIGGLE_OFF, S_MY_CODE, S_HELP, sure ? S_SURE : S_CLEAR_ALL };
	for (int i = 0; i < MENU2_N; i++) button(menu2Btn(i), MENU2_ICONS[i], T(l2[i]), (i == 2 && wiggleOn) || (i == 5 && sure), 2);
}

static void drawHelpPanel(void) {
	panel(T(S_HELP), icons_help_idx);
	drawPanelClose();
	float x = 24, y = 36;
	const char* keys[] = { "↑↓", "←→", "L / R", "X", "Y", "SELECT", "ZL / ZR" };
	const char* zoom = "Zoom";
	for (int i = 0; i < 7; i++) {
		drawText(keys[i], x, y + i * 17, 0.42f, C_SEL_LINE, 0);
		const StrId what[] = { S_H_LAYER, S_H_DEPTH, S_H_UNDO, S_H_PEN, S_H_HIDE, S_H_DIM };
		drawTextFit(i < 6 ? T(what[i]) : zoom, x + 70, y + i * 17, 0.42f, 200, C_TEXT, 0);
	}
	drawTextFit(T(S_ZOOM_HINT), 160, y + 122, 0.38f, 280, C_TEXT2, C2D_AlignCenter);
	drawTextFit(T(S_H_3D1), 160, y + 136, 0.38f, 280, C_TEXT2, C2D_AlignCenter);
}

// ---------------------------------------------------------------- mi código (identidad en Sketch Plaza)
static Rect codeUseBtn(void) { Rect r = { 70, 148, 180, 26 }; return r; }

static void drawCodePanel(void) {
	panel(T(S_MY_CODE), icons_key_idx);
	drawPanelClose();
	drawTextFit(T(S_CODE_TITLE), 160, 36, 0.46f, 280, C_TEXT, C2D_AlignCenter);
	const char* t = netToken();
	rrectBordered(28, 56, 264, 50, 8, C_BTN_LINE, C_WHITE, C_WHITE);
	char line[24];
	for (int row = 0; row < 2; row++) {
		// 4 grupos de 4 por línea: xxxx-xxxx-xxxx-xxxx
		int o = 0;
		for (int g = 0; g < 4; g++) {
			if (g) line[o++] = '-';
			for (int k = 0; k < 4; k++) line[o++] = t[0] ? t[row * 16 + g * 4 + k] : '?';
		}
		line[o] = 0;
		drawText(line, 160, 60 + row * 22, 0.6f, C_SEL_LINE, C2D_AlignCenter);
	}
	drawTextFit(T(S_CODE_INFO1), 160, 112, 0.4f, 280, C_TEXT2, C2D_AlignCenter);
	drawTextFit(T(S_CODE_INFO2), 160, 126, 0.4f, 280, C_TEXT2, C2D_AlignCenter);
	button(codeUseBtn(), icons_key_idx, T(S_CODE_USE), false, 2);
}

static void enterCode(void) {
	SwkbdState kb;
	char in[64] = "";
	swkbdInit(&kb, SWKBD_TYPE_QWERTY, 2, 40);
	swkbdSetHintText(&kb, T(S_CODE_HINT));
	swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, T(S_CANCEL), false);
	swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "OK", true);
	if (swkbdInputText(&kb, in, sizeof(in)) != SWKBD_BUTTON_RIGHT) return;
	if (netSetToken(in)) { showToast(T(S_CODE_OK)); play(SND_OPEN); }
	else errorToast(T(S_CODE_BAD));
}

// ---------------------------------------------------------------- lienzo
static void drawCanvasView(void) {
	C2D_DrawRectSolid(0, 0, 0.5f, BOT_W, VIEW_H, rgbaToC2D(PAPERS[paper].rgba, 0xFF));
	C2D_ImageTint dim;
	C2D_AlphaImageTint(&dim, 0.32f);
	float sc = viewS();
	for (int i = 0; i < nLayers; i++) {
		Layer* L = layers[i];
		if (!L->visible) continue;
		bool faded = dimOthers && L != active;
		C2D_DrawImageAt(L->img, -viewOX * sc, -viewOY * sc, 0.5f, faded ? &dim : NULL, sc, sc);
	}
	drawShapePreview(viewOX, viewOY, sc);
	if (overlay != OV_NONE) return;
	// botón de zoom
	{
		Rect z = zoomBtn();
		bool p = pressed(z);
		shadowUnder(z.x, z.y, z.w, z.h, 10);
		rrectBordered(z.x, z.y + p, z.w, z.h, 10, zoomIdx ? C_SEL_LINE : C_BTN_LINE, zoomIdx ? C_SEL_T : C_BTN_T, zoomIdx ? C_SEL_B : C_BTN_B);
		const char* zl[3] = { "x1", "x2", "x4" };
		drawText(zl[zoomIdx], z.x + z.w / 2, z.y + 3 + p, 0.42f, zoomIdx ? C_WHITE : C_TEXT, C2D_AlignCenter);
	}
	// Indicador de la capa activa
	char buf[48];
	char name[32];
	snprintf(name, sizeof(name), T(S_LAYER_N), active->id);
	snprintf(buf, sizeof(buf), "%s   %+d%s", name, active->depth, active->visible ? "" : T(S_HIDDEN_SUFFIX));
	float w = textWidth(buf, 0.4f) + 34;
	shadowUnder(4, 4, w, 20, 10);
	rrectBordered(4, 4, w, 20, 10, C_BTN_LINE, C_BTN_T, C_BTN_B);
	drawIcon(icons_depth_idx, 17, 14, 16);
	drawText(buf, 28, 7, 0.4f, C_TEXT, 0);
}

static void drawToast(void) {
	if (!toast[0] || osGetTime() >= toastUntil) return;
	float w = textWidth(toast, 0.45f) + 28;
	if (w > BOT_W - 10) w = BOT_W - 10;
	float x = (BOT_W - w) / 2, y = VIEW_H - 32;
	shadowUnder(x, y, w, 24, 12);
	rrectBordered(x, y, w, 24, 12, C_SEL_LINE, C_WHITE, C2D_Color32(0xEC, 0xF6, 0xFD, 0xFF));
	drawTextFit(toast, BOT_W / 2, y + 4, 0.45f, w - 24, C_TEXT, C2D_AlignCenter);
}

#include "export.inc"
#include "gallery.inc"
#include "mine.inc"
#include "camera.inc"

static void drawTop(float eye, float slider) {
	for (int i = 0; i < nLayers; i++) {
		Layer* L = layers[i];
		if (!L->visible) continue;
		float off = L->depth * PARALLAX * slider * eye;
		C2D_DrawImageAt(L->img, off, 0, 0.5f, NULL, 1.0f, 1.0f);
		if (L == active) drawShapePreview(-off, 0, 1.0f);
	}
	if (!anyDrawn) {
		// Tarjeta de bienvenida (flota un poco en 3D)
		float o = 2 * PARALLAX * slider * eye;
		float x = 70 + o, y = 52, w = 260, h = 136;
		shadowUnder(x, y, w, h, 12);
		rrect(x, y, w, h, 12, C_BTN_LINE, C_BTN_LINE);
		rrect(x + 1, y + 1, w - 2, h - 2, 11, C_WHITE, C2D_Color32(0xEE, 0xF0, 0xF4, 0xFF));
		rrect(x + 1, y + 1, w - 2, 30, 11, C_HEAD_T, C_HEAD_B);
		{ u32 m = lerpCol(C_HEAD_T, C_HEAD_B, 11.0f / 30); C2D_DrawRectangle(x + 1, y + 12, 0.5f, w - 2, 19, m, m, C_HEAD_B, C_HEAD_B); }
		drawIcon(icons_layers_idx, x + 20, y + 16, 22);
		drawText("Layer Sketch 3D", x + 36, y + 6, 0.62f, C_TEXT, 0);
		drawIcon(icons_pencil_idx, x + 22, y + 54, 22);
		drawTextFit(T(S_W_1), x + 40, y + 46, 0.46f, w - 50, C_TEXT, 0);
		drawIcon(icons_depth_idx, x + 22, y + 82, 22);
		drawTextFit(T(S_W_2), x + 40, y + 74, 0.46f, w - 50, C_TEXT, 0);
		drawTextFit(T(wiggleActive(osGet3DSliderState()) ? S_W_3B : S_W_3), x + w / 2, y + 106, 0.42f, w - 20, C_TEXT2, C2D_AlignCenter);
	}
}

#ifdef TEST_SCREEN
// Solo en compilaciones de prueba: guarda lo que muestra la pantalla en la SD (PPM)
static void dumpScreen(gfxScreen_t scr, const char* path) {
	u16 fw, fh;
	u8* fb = gfxGetFramebuffer(scr, GFX_LEFT, &fw, &fh);
	FILE* f = fopen(path, "wb");
	if (!f) return;
	fprintf(f, "P6 %d %d 255\n", fh, fw);
	for (int y = 0; y < fw; y++)
		for (int x = 0; x < fh; x++) {
			u8* p = fb + (x * fw + (fw - 1 - y)) * 3;
			u8 rgb[3] = { p[2], p[1], p[0] };
			fwrite(rgb, 1, 3, f);
		}
	fclose(f);
}
#endif

// ================================================================ main
int main(void) {
	osSetSpeedupEnable(true);
	langInit();
	loadSettings();
	gfxInitDefault();
	gfxSet3D(true);
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS * 4);
	C2D_Prepare();

	C3D_RenderTarget* topL = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	C3D_RenderTarget* topR = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);
	C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	textBuf = C2D_TextBufNew(4096);
	measBuf = C2D_TextBufNew(256);
	iconSheet = C2D_SpriteSheetLoadFromMem(icons_t3x, icons_t3x_size);
	soundInit();

	migrateOldSave();
	if (curId && loadDrawingId(curId)) {
		char tp[64];
		minePath(tp, sizeof(tp), curId, "thm");
		if (!fileExists(tp)) writeThumbFile(curId);     // dibujos de la versión anterior
		showToast(T(S_LOADED));
	} else resetDrawing();
#if defined(TEST_SCREEN) && TEST_SCREEN == 1
	overlay = OV_MENU;          // solo para capturas de prueba
#elif defined(TEST_SCREEN) && TEST_SCREEN == 2
	openGallery();
	gTab = TAB_CH;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 3
	overlay = OV_SIZES; shape = SHAPE_OVAL; opacityIdx = 1;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 4
	openMine();
#elif defined(TEST_SCREEN) && TEST_SCREEN == 5
	overlay = OV_CODE;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 6
	// dibujo nuevo con formas semitransparentes que se solapan, guardado, y zoom x2
	resetDrawing();
	color = 0xE53935FF; opacityIdx = 1; sizeIdx = 5; shape = SHAPE_OVAL;
	beginStroke(active); commitShape(active, 40, 30, 250, 210); strokeBase = NULL;
	color = 0x1E88E5FF; opacityIdx = 3; sizeIdx = 3; shape = SHAPE_RECT;
	active = layers[2];
	beginStroke(active); commitShape(active, 150, 60, 360, 200); strokeBase = NULL;
	shape = SHAPE_LINE; color = 0x43A047FF; opacityIdx = 2;
	beginStroke(active); commitShape(active, 20, 220, 380, 20); strokeBase = NULL;
	saveDrawing();
	setZoom(1);
#elif defined(TEST_SCREEN) && TEST_SCREEN == 7
	exportPhoto();
#elif defined(TEST_SCREEN) && TEST_SCREEN == 8
	openCamera();
#elif defined(TEST_SCREEN) && TEST_SCREEN == 9
	overlay = OV_HELP;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 10
	openGallery();
#elif defined(TEST_SCREEN) && TEST_SCREEN == 11
	// pantalla principal tal cual
#elif defined(TEST_SCREEN) && TEST_SCREEN == 12
	overlay = OV_LAYERS;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 13
	overlay = OV_COLORS;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 14
	openGallery();
	gTab = 0;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 15
	overlay = OV_MENU; confirmWhat = CONFIRM_ALL; confirmUntil = osGetTime() + 600000;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 20
	confirmWhat = CONFIRM_ALL; confirmUntil = osGetTime() + 600000; showToast(T(S_CLEAR_ALL_ASK)); toastUntil = osGetTime() + 600000;
#elif defined(TEST_SCREEN) && TEST_SCREEN == 16
	overlay = OV_LAYERS; confirmWhat = CONFIRM_LAYER; confirmUntil = osGetTime() + 600000;
#endif

	bool drawing = false;
	float lastX = 0, lastY = 0;
	bool quit = false;

	while (aptMainLoop() && !quit) {
		hidScanInput();
		u32 down = hidKeysDown(), held = hidKeysHeld(), up = hidKeysUp();
		hidTouchRead(&touchNow);
		touching = (held & KEY_TOUCH) != 0;
		int prevOverlay = overlay;

#ifdef TEST_SCREEN
		static int testFrames = 0;
#if TEST_SCREEN == 10
		if (testFrames == 400) gRemix();
#endif
#if TEST_SCREEN == 17 || TEST_SCREEN == 18 || TEST_SCREEN == 19
		{   // 17: borrar todo · 18: borrar todo y deshacer · 19: vaciar la capa activa y deshacer
			static int before = -1, afterClear = -1, afterUndo = -1;
			int f = testFrames;
			if (f == 100 || f == 300 || f == 470) {
				int n = 0; for (int i = 0; i < nLayers; i++) if (!layerEmpty(layers[i])) n++;
				if (f == 100) before = n; else if (f == 300) afterClear = n; else afterUndo = n;
			}
			if (f == 200) { if (TEST_SCREEN == 19) active = layers[nLayers - 1]; clearLayers(TEST_SCREEN != 19); showToast(T(TEST_SCREEN == 19 ? S_LAYER_CLEARED : S_ALL_CLEARED)); }
			if (f == 400 && TEST_SCREEN != 17) restore(undoStack, &nUndo, redoStack, &nRedo);
			if (f == 475) { FILE* tf = fopen("sdmc:/3ds/Dibujo3D/test_clear.txt", "w"); if (tf) { fprintf(tf, "capas=%d con_dibujo: antes=%d tras_borrar=%d tras_deshacer=%d undo=%d\n", nLayers, before, afterClear, afterUndo, nUndo); fclose(tf); } }
			if (TEST_SCREEN == 17 && f == 380) showToast(T(S_ALL_CLEARED));
		}
#endif
#if TEST_SCREEN == 8
		if (testFrames == 600) {   // después de la captura: la captura muestra la vista previa
			FILE* tf = fopen("sdmc:/3ds/Dibujo3D/test_cam.txt", "w");
			if (tf) { fprintf(tf, "frame=%d capas_antes=%d\n", camHaveFrame, nLayers); fclose(tf); }
			camTakePhoto();
		}
#endif
		if (++testFrames == 480) {
			gspWaitForVBlank();
			dumpScreen(GFX_TOP, "sdmc:/3ds/Dibujo3D/test_top.ppm");
			dumpScreen(GFX_BOTTOM, "sdmc:/3ds/Dibujo3D/test_bot.ppm");
			break;
		}
#endif
		// ---------------- comunidad: resultados de red y galería
		netDispatch();
		galleryPump();
		if (inGallery) {
			static touchPosition gDown, gLast;
			if (down & KEY_TOUCH) gDown = touchNow;
			if (touching) gLast = touchNow;
			galleryInput(down, up, gDown, gLast);
			if (inGallery) {
				float sl = osGet3DSliderState();
				u32 bg = C2D_Color32(0xE9, 0xEA, 0xEE, 0xFF);
				C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
				C2D_TextBufClear(textBuf);
				C2D_TargetClear(topL, bg);
				C2D_SceneBegin(topL);
				drawGalleryTop(1.0f, viewAmount(sl));
				if (sl > 0.0f) {
					C2D_TargetClear(topR, bg);
					C2D_SceneBegin(topR);
					drawGalleryTop(-1.0f, sl);
				}
				C2D_TargetClear(bot, C_BAR_B);
				C2D_SceneBegin(bot);
				drawGalleryBottom();
				drawToast();
				C3D_FrameEnd(0);
				continue;
			}
			down = up = 0;   // al salir, que el mismo toque no pinte
			drawing = false;
		}
		if (inMine || inCamera) {
			static touchPosition mDown, mLast;
			if (down & KEY_TOUCH) mDown = touchNow;
			if (touching) mLast = touchNow;
			if (inMine) { mineInput(down, up, mDown, mLast); minePump(); }
			else { cameraInput(down, up, mDown, mLast); camPump(); }
			if (inMine || inCamera) {
				float sl = osGet3DSliderState();
				u32 bg = C2D_Color32(0xE9, 0xEA, 0xEE, 0xFF);
				C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
				C2D_TextBufClear(textBuf);
				C2D_TargetClear(topL, inCamera ? C2D_Color32(0x20, 0x22, 0x2A, 0xFF) : bg);
				C2D_SceneBegin(topL);
				if (inMine) drawMineTop(1.0f, viewAmount(sl)); else drawCameraTop(0);
				if (sl > 0.0f) {
					C2D_TargetClear(topR, inCamera ? C2D_Color32(0x20, 0x22, 0x2A, 0xFF) : bg);
					C2D_SceneBegin(topR);
					if (inMine) drawMineTop(-1.0f, sl); else drawCameraTop(1);
				}
				C2D_TargetClear(bot, C_BAR_B);
				C2D_SceneBegin(bot);
				if (inMine) drawMineBottom(); else drawCameraBottom();
				drawToast();
				C3D_FrameEnd(0);
				continue;
			}
			down = up = 0;
			drawing = false;
		}

		if (down & KEY_START) overlay = overlay == OV_MENU ? OV_NONE : OV_MENU;
		if (down & KEY_B) overlay = OV_NONE;
		if (down & KEY_L) { if (restore(undoStack, &nUndo, redoStack, &nRedo)) play(SND_TICK); else errorToast(T(S_NOTHING_UNDO)); }
		if (down & KEY_R) { if (restore(redoStack, &nRedo, undoStack, &nUndo)) play(SND_TICK); else errorToast(T(S_NOTHING_REDO)); }
		if (down & KEY_X) { tool = tool == TOOL_ERASER ? TOOL_PEN : TOOL_ERASER; play(SND_TICK); showToast(T(tool == TOOL_ERASER ? S_T_ERASER : S_T_PEN)); }
		if (down & KEY_Y) { active->visible = !active->visible; unsaved = true; play(SND_TICK); showToast(T(active->visible ? S_LAYER_VISIBLE : S_LAYER_HIDDEN)); }
		if (down & KEY_SELECT) { dimOthers = !dimOthers; play(SND_TICK); showToast(T(dimOthers ? S_DIM_ON : S_DIM_OFF)); }
		// Con zoom, el Circle Pad mueve el lienzo en lugar de cambiar de capa
		u32 nav = down;
		if (zoomIdx > 0) nav &= ~(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT);
		if (nav & (KEY_DUP | KEY_CPAD_UP)) { int i = activeIndex(); if (i < nLayers - 1) { active = layers[i + 1]; play(SND_TICK); } }
		if (nav & (KEY_DDOWN | KEY_CPAD_DOWN)) { int i = activeIndex(); if (i > 0) { active = layers[i - 1]; play(SND_TICK); } }
		if (nav & (KEY_DRIGHT | KEY_CPAD_RIGHT)) { changeDepth(+1); play(SND_TICK); }
		if (nav & (KEY_DLEFT | KEY_CPAD_LEFT)) { changeDepth(-1); play(SND_TICK); }
		if (down & KEY_ZR) { setZoom(zoomIdx + 1); play(SND_TICK); }
		if (down & KEY_ZL) { setZoom(zoomIdx - 1); play(SND_TICK); }
		if (zoomIdx > 0) {
			circlePosition cp, cs;
			hidCircleRead(&cp);
			hidCstickRead(&cs);
			float dx = 0, dy = 0;
			if (abs(cp.dx) > 24 || abs(cp.dy) > 24) { dx += cp.dx; dy += cp.dy; }
			if (abs(cs.dx) > 24 || abs(cs.dy) > 24) { dx += cs.dx; dy += cs.dy; }
			if (dx || dy) { viewOX += dx / 156.0f * 5 / viewS(); viewOY -= dy / 156.0f * 5 / viewS(); clampView(); }
		}

		// ---------------- táctil (se actúa al soltar en botones, como en el sistema)
		static Rect downOn;
		static int downKind = 0;       // 0 = nada, 1 = botón/UI, 2 = lienzo
		static touchPosition downPos, panPrev;
		if (down & KEY_TOUCH) {
			downPos = touchNow;
			int x = touchNow.px, y = touchNow.py;
			downKind = (overlay == OV_NONE && y < VIEW_H) ? 2 : 1;
			(void)downOn;
			if (downKind == 2 && hit(zoomBtn(), x, y)) downKind = 1;
			if (downKind == 2 && zoomIdx > 0 && (held & KEY_B)) { downKind = 3; panPrev = touchNow; }   // B + arrastrar: mover el lienzo
			if (downKind == 2) {
				float cx = viewOX + x / viewS(), cy = viewOY + y / viewS();
				if (!active->visible) { errorToast(T(S_LAYER_IS_HIDDEN)); downKind = 0; }
				else if (tool == TOOL_FILL) {
					beginEdit(active);
					floodFill(active, (int)cx, (int)cy, (color & 0xFFFFFF00) | (u8)(255 * OPACITIES[opacityIdx]));
					play(SND_TICK);
					downKind = 0;
				} else if (shape != SHAPE_FREE) {
					shapeDragging = true;
					shapeAX = shapeBX = cx; shapeAY = shapeBY = cy;
				} else {
					beginStroke(active);
					drawing = true;
					stamp(active, cx, cy, SIZES[sizeIdx], color, tool == TOOL_ERASER);
					lastX = cx; lastY = cy;
				}
			}
		} else if (touching && downKind == 3) {
			viewOX -= (touchNow.px - panPrev.px) / viewS();
			viewOY -= (touchNow.py - panPrev.py) / viewS();
			clampView();
			panPrev = touchNow;
		} else if (shapeDragging && touching) {
			if (touchNow.py < VIEW_H + 4) { shapeBX = viewOX + touchNow.px / viewS(); shapeBY = viewOY + touchNow.py / viewS(); }
		} else if (drawing && touching) {
			float cx = viewOX + touchNow.px / viewS(), cy = viewOY + touchNow.py / viewS();
			if (touchNow.py < VIEW_H + 4 && (fabsf(cx - lastX) >= 0.5f || fabsf(cy - lastY) >= 0.5f)) {
				strokeTo(active, lastX, lastY, cx, cy);
				lastX = cx; lastY = cy;
			}
		}
		if (shapeDragging && (up & KEY_TOUCH)) {
			shapeDragging = false;
			if (fabsf(shapeBX - shapeAX) + fabsf(shapeBY - shapeAY) >= 2) {
				beginStroke(active);
				commitShape(active, shapeAX, shapeAY, shapeBX, shapeBY);
				strokeBase = NULL;
				play(SND_TICK);
			}
		}

		static touchPosition lastTouch;
		if (touching) lastTouch = touchNow;
		if ((up & KEY_TOUCH) && downKind == 1) {
			int x = lastTouch.px, y = lastTouch.py;
			int ox = downPos.px, oy = downPos.py;
			// Solo cuenta si se soltó sobre el mismo botón que se tocó
			#define TAP(r) (hit((r), x, y) && hit((r), ox, oy))
			bool handled = false;
			if (overlay == OV_NONE && TAP(zoomBtn())) {
				setZoom((zoomIdx + 1) % 3);
				if (zoomIdx == 0) { viewOX = viewOY = 0; }
				else showToast(T(S_ZOOM_HINT));
				play(SND_TICK);
				handled = true;
			} else if (y >= BAR_Y - 2) {
				for (int i = 0; i < NUM_TOOLS; i++) {
					if (!TAP(toolRect(i))) continue;
					handled = true;
					switch (i) {
						case 0: tool = TOOL_PEN; overlay = OV_NONE; play(SND_TICK); break;
						case 1: tool = TOOL_ERASER; overlay = OV_NONE; play(SND_TICK); break;
						case 2: tool = TOOL_FILL; overlay = OV_NONE; play(SND_TICK); break;
						case 3: overlay = overlay == OV_COLORS ? OV_NONE : OV_COLORS; break;
						case 4: overlay = overlay == OV_SIZES ? OV_NONE : OV_SIZES; break;
						case 5: overlay = overlay == OV_LAYERS ? OV_NONE : OV_LAYERS; break;
						case 6: if (restore(undoStack, &nUndo, redoStack, &nRedo)) play(SND_TICK); else errorToast(T(S_NOTHING_UNDO)); break;
						case 7:
							if (confirming(CONFIRM_ALL)) {
								confirmWhat = CONFIRM_NONE;
								if (clearLayers(true)) { overlay = OV_NONE; showToast(T(S_ALL_CLEARED)); play(SND_CLOSE); } else play(SND_ERROR);
							} else { confirmWhat = CONFIRM_ALL; confirmUntil = osGetTime() + 3000; showToast(T(S_CLEAR_ALL_ASK)); play(SND_TICK); }
							break;
						case 8: overlay = overlay == OV_MENU ? OV_NONE : OV_MENU; break;
					}
				}
			} else if (overlay != OV_NONE && TAP(panelClose())) {
				overlay = OV_NONE;
				handled = true;
			} else if (overlay == OV_COLORS) {
				for (int i = 0; i < 32; i++) if (TAP(colorCell(i))) {
					color = PALETTE[i];
					if (tool == TOOL_ERASER) tool = TOOL_PEN;
					overlay = OV_NONE;
					handled = true;
				}
			} else if (overlay == OV_SIZES) {
				for (int i = 0; i < 6; i++) if (TAP(sizeCell(i))) { sizeIdx = i; play(SND_TICK); handled = true; }
				for (int i = 0; i < NUM_SHAPES; i++) if (TAP(shapeCell(i))) { shape = i; if (tool == TOOL_FILL) tool = TOOL_PEN; play(SND_TICK); handled = true; }
				for (int i = 0; i < 4; i++) if (TAP(opCell(i))) { opacityIdx = i; play(SND_TICK); handled = true; }
			} else if (overlay == OV_LAYERS) {
				for (int row = 0; row < nLayers; row++) {
					Layer* L = layers[nLayers - 1 - row];
					if (TAP(layerEye(row))) { L->visible = !L->visible; unsaved = true; play(SND_TICK); }
					else if (TAP(layerMinus(row))) { active = L; if (L->depth > MIN_DEPTH) { changeDepth(-1); play(SND_TICK); } else play(SND_ERROR); }
					else if (TAP(layerPlus(row))) { active = L; if (L->depth < MAX_DEPTH) { changeDepth(+1); play(SND_TICK); } else play(SND_ERROR); }
					else if (TAP(layerRow(row))) { active = L; play(SND_TICK); }
					else continue;
					handled = true;
					break;
				}
				if (TAP(btnNew())) { int before = nLayers; addLayer(); play(nLayers > before ? SND_OPEN : SND_ERROR); handled = true; }
				if (TAP(btnDel())) { int before = nLayers; deleteActive(); play(nLayers < before ? SND_CLOSE : SND_ERROR); handled = true; }
				if (TAP(btnClear())) {
					if (confirming(CONFIRM_LAYER)) {
						confirmWhat = CONFIRM_NONE;
						if (clearLayers(false)) { showToast(T(S_LAYER_CLEARED)); play(SND_CLOSE); } else play(SND_ERROR);
					} else { confirmWhat = CONFIRM_LAYER; confirmUntil = osGetTime() + 3000; showToast(T(S_CLEAR_ASK)); play(SND_TICK); }
					handled = true;
				}
			} else if (overlay == OV_MENU) {
				if (TAP(menuBtn(0))) { bool ok = saveDrawing(); showToast(T(ok ? S_SAVED : S_SAVE_FAILED)); play(ok ? SND_OPEN : SND_ERROR); handled = true; }
				if (TAP(menuBtn(1))) { paper = (paper + 1) % NUM_PAPERS; unsaved = true; play(SND_TICK); handled = true; }
				if (TAP(menuBtn(2))) { openMine(); handled = true; }
				if (TAP(menuBtn(3))) { startPublish(); handled = true; }
				if (TAP(menuBtn(4))) { openGallery(); handled = true; }
				if (TAP(menuBtn(5))) quit = true;
				if (TAP(menu2Btn(0))) {
					overlay = OV_NONE;
					if (!anyDrawn) errorToast(T(S_DRAW_FIRST));
					else { bool ok = exportPhoto(); showToast(T(ok ? S_EXPORTED : S_EXPORT_FAIL)); play(ok ? SND_OPEN : SND_ERROR); }
					handled = true;
				}
				if (TAP(menu2Btn(1))) { openCamera(); handled = true; }
				if (TAP(menu2Btn(2))) { wiggleOn = !wiggleOn; saveSettings(); play(SND_TICK); if (wiggleOn) showToast(T(S_WIGGLE_HINT)); handled = true; }
				if (TAP(menu2Btn(5))) {
					if (confirming(CONFIRM_ALL)) {
						confirmWhat = CONFIRM_NONE;
						if (clearLayers(true)) { overlay = OV_NONE; showToast(T(S_ALL_CLEARED)); play(SND_CLOSE); } else play(SND_ERROR);
					} else { confirmWhat = CONFIRM_ALL; confirmUntil = osGetTime() + 3000; play(SND_TICK); }
					handled = true;
				}
				if (TAP(menu2Btn(3))) { overlay = OV_CODE; handled = true; }
				if (TAP(menu2Btn(4))) { overlay = OV_HELP; handled = true; }
			} else if (overlay == OV_CODE) {
				if (TAP(codeUseBtn())) { enterCode(); handled = true; }
			} else if (overlay == OV_HELP) {
				handled = hit(panelRect, x, y);
			}
			// Tocar fuera de la ventana la cierra
			if (!handled && overlay != OV_NONE && y < VIEW_H && !hit(panelRect, x, y) && !hit(panelRect, ox, oy)) overlay = OV_NONE;
			#undef TAP
		}
		if (up & KEY_TOUCH) { drawing = false; downKind = 0; }
		if (!touching) drawing = false;

		if (overlay != prevOverlay) play(overlay == OV_NONE ? SND_CLOSE : SND_OPEN);

		// Subir a la GPU lo que cambió
		for (int i = 0; i < nLayers; i++)
			if (layers[i]->dirty) { C3D_TexFlush(&layers[i]->tex); layers[i]->dirty = false; }

		// ---------------- pintar
		float slider = osGet3DSliderState();
		u32 paperCol = rgbaToC2D(PAPERS[paper].rgba, 0xFF);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TextBufClear(textBuf);

		C2D_TargetClear(topL, paperCol);
		C2D_SceneBegin(topL);
		drawTop(1.0f, viewAmount(slider));
		if (slider > 0.0f) {
			C2D_TargetClear(topR, paperCol);
			C2D_SceneBegin(topR);
			drawTop(-1.0f, slider);
		}

		C2D_TargetClear(bot, C_BAR_B);
		C2D_SceneBegin(bot);
		drawCanvasView();
		if (overlay == OV_COLORS) drawColorsPanel();
		if (overlay == OV_SIZES) drawSizesPanel();
		if (overlay == OV_LAYERS) drawLayersPanel();
		if (overlay == OV_MENU) drawMenuPanel();
		if (overlay == OV_HELP) drawHelpPanel();
		if (overlay == OV_CODE) drawCodePanel();
		drawToolbar();
		drawToast();
		drawPublishing();
		C3D_FrameEnd(0);
	}

	if (inCamera) camStop();
#ifndef TEST_SCREEN
	saveIfNeeded();
#endif
	free(strokeMask);

	for (int i = 0; i < nLayers; i++) freeLayer(layers[i]);
	clearStack(undoStack, &nUndo);
	clearStack(redoStack, &nRedo);
	galleryFreeTex();
	if (netOn) netExit();
	soundExit();
	C2D_SpriteSheetFree(iconSheet);
	C2D_TextBufDelete(measBuf);
	C2D_TextBufDelete(textBuf);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
