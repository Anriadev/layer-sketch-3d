// Exportar el dibujo: PNG plano y foto 3D (.MPO) para la app Cámara Nintendo 3DS.
// Se incluye desde main.c.

#include <png.h>
#include <jpeglib.h>
#include <dirent.h>

#define EXPORT_DIR  SAVE_DIR "/fotos"
#define MPO_DIR     "sdmc:/DCIM/100LSK3D"     // carpeta DCF propia: no choca con las fotos de la Cámara
#define MPO_W 640
#define MPO_H 480

typedef struct { u8* p; size_t n, cap; } MemBuf;

static bool memPut(MemBuf* b, const void* d, size_t n) {
	if (b->n + n > b->cap) {
		size_t cap = b->cap ? b->cap * 2 : 65536;
		while (cap < b->n + n) cap *= 2;
		u8* np = realloc(b->p, cap);
		if (!np) return false;
		b->p = np;
		b->cap = cap;
	}
	memcpy(b->p + b->n, d, n);
	b->n += n;
	return true;
}

// Compone las capas visibles sobre el papel en RGB (w x h).
// El lienzo se escala por sc y se coloca en (ox, oy); cada nivel de profundidad
// desplaza la capa `shift` píxeles en horizontal (para el ojo izquierdo/derecho).
static void composeRGB(u8* out, int w, int h, float sc, int ox, int oy, float shift) {
	u32 pc = PAPERS[paper].rgba;
	int pr = pc >> 24, pg = (pc >> 16) & 0xFF, pb = (pc >> 8) & 0xFF;
	int lx[MAX_LAYERS];
	for (int i = 0; i < nLayers; i++) lx[i] = (int)lroundf(layers[i]->depth * shift);
	float inv = 1.0f / sc;
	for (int y = 0; y < h; y++) {
		u8* o = out + y * w * 3;
		int cy = (int)((y - oy) * inv);
		bool rowIn = y >= oy && cy >= 0 && cy < CH;
		for (int x = 0; x < w; x++, o += 3) {
			int r = pr, g = pg, b = pb;
			if (rowIn) {
				for (int i = 0; i < nLayers; i++) {
					Layer* L = layers[i];
					if (!L->visible) continue;
					int cx = (int)((x - ox - lx[i]) * inv);
					if (x - ox - lx[i] < 0 || cx >= CW) continue;
					u32 c = L->px[cy * CW + cx];
					int a = c & 0xFF;
					if (!a) continue;
					r += (((int)(c >> 24) - r) * a) / 255;
					g += (((int)((c >> 16) & 0xFF) - g) * a) / 255;
					b += (((int)((c >> 8) & 0xFF) - b) * a) / 255;
				}
			}
			o[0] = r; o[1] = g; o[2] = b;
		}
	}
}

// ---------------------------------------------------------------- PNG
static void pngWriteFn(png_structp png, png_bytep d, png_size_t n) {
	if (!memPut((MemBuf*)png_get_io_ptr(png), d, n)) png_error(png, "mem");
}
static void pngFlushFn(png_structp png) { (void)png; }

// RGB -> PNG en memoria (el llamador libera)
static u8* encodePNG(const u8* rgb, int w, int h, size_t* outLen) {
	MemBuf b = { 0 };
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	if (!png) return NULL;
	png_infop info = png_create_info_struct(png);
	if (!info || setjmp(png_jmpbuf(png))) { png_destroy_write_struct(&png, &info); free(b.p); return NULL; }
	png_set_write_fn(png, &b, pngWriteFn, pngFlushFn);
	png_set_compression_level(png, 6);
	png_set_IHDR(png, info, w, h, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
	png_write_info(png, info);
	for (int y = 0; y < h; y++) png_write_row(png, (png_bytep)(rgb + y * w * 3));
	png_write_end(png, NULL);
	png_destroy_write_struct(&png, &info);
	*outLen = b.n;
	return b.p;
}

// El dibujo plano 400x240 en PNG (también sirve de vista previa al publicar)
static u8* drawingPNG(size_t* len) {
	u8* rgb = malloc(CW * CH * 3);
	if (!rgb) return NULL;
	composeRGB(rgb, CW, CH, 1.0f, 0, 0, 0);
	u8* png = encodePNG(rgb, CW, CH, len);
	free(rgb);
	return png;
}

// ---------------------------------------------------------------- JPEG / MPO
static u8* encodeJPEG(const u8* rgb, int w, int h, unsigned long* outLen) {
	struct jpeg_compress_struct ci;
	struct jpeg_error_mgr err;
	ci.err = jpeg_std_error(&err);
	jpeg_create_compress(&ci);
	unsigned char* buf = NULL;
	*outLen = 0;
	jpeg_mem_dest(&ci, &buf, outLen);
	ci.image_width = w;
	ci.image_height = h;
	ci.input_components = 3;
	ci.in_color_space = JCS_RGB;
	jpeg_set_defaults(&ci);
	jpeg_set_quality(&ci, 92, TRUE);
	ci.write_JFIF_header = FALSE;   // las cabeceras Exif/MPF van justo tras SOI
	jpeg_start_compress(&ci, TRUE);
	while (ci.next_scanline < ci.image_height) {
		JSAMPROW row = (JSAMPROW)(rgb + ci.next_scanline * w * 3);
		jpeg_write_scanlines(&ci, &row, 1);
	}
	jpeg_finish_compress(&ci);
	jpeg_destroy_compress(&ci);
	return buf;
}

static void put16le(u8* p, u16 v) { p[0] = v; p[1] = v >> 8; }
static void put32le(u8* p, u32 v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void ifdEntry(u8* p, u16 tag, u16 type, u32 count, u32 value) { put16le(p, tag); put16le(p + 2, type); put32le(p + 4, count); put32le(p + 8, value); }

// APP1 Exif mínimo: la Cámara de la 3DS reconoce sus fotos por Make/Model/Software
static size_t exifApp1(u8* o) {
	static const char make[] = "Nintendo", model[] = "Nintendo 3DS", soft[] = "00204";
	u8* t = o + 10;                                  // inicio del TIFF
	memcpy(t, "II*\0", 4); put32le(t + 4, 8);
	put16le(t + 8, 3);
	u32 data = 8 + 2 + 3 * 12 + 4;
	ifdEntry(t + 10, 0x010F, 2, sizeof(make), data);
	ifdEntry(t + 22, 0x0110, 2, sizeof(model), data + sizeof(make));
	ifdEntry(t + 34, 0x0131, 2, sizeof(soft), data + sizeof(make) + sizeof(model));
	put32le(t + 46, 0);
	memcpy(t + data, make, sizeof(make));
	memcpy(t + data + sizeof(make), model, sizeof(model));
	memcpy(t + data + sizeof(make) + sizeof(model), soft, sizeof(soft));
	size_t tiffLen = data + sizeof(make) + sizeof(model) + sizeof(soft);
	o[0] = 0xFF; o[1] = 0xE1;
	u16 L = 2 + 6 + tiffLen;
	o[2] = L >> 8; o[3] = L;
	memcpy(o + 4, "Exif\0\0", 6);
	return 4 + 6 + tiffLen;
}

// APP2 MPF. first: índice con las 2 imágenes; si no, atributos de la 2ª imagen.
#define MPF_INDEX_LEN (4 + 4 + 8 + 2 + 3 * 12 + 4 + 32)
#define MPF_ATTR_LEN  (4 + 4 + 8 + 2 + 2 * 12 + 4)
static void mpfApp2(u8* o, bool first, u32 size1, u32 size2, u32 off2) {
	size_t len = first ? MPF_INDEX_LEN : MPF_ATTR_LEN;
	o[0] = 0xFF; o[1] = 0xE2;
	o[2] = (len - 2) >> 8; o[3] = len - 2;
	memcpy(o + 4, "MPF\0", 4);
	u8* t = o + 8;
	memcpy(t, "II*\0", 4); put32le(t + 4, 8);
	if (first) {
		put16le(t + 8, 3);
		ifdEntry(t + 10, 0xB000, 7, 4, 0); memcpy(t + 18, "0100", 4);
		ifdEntry(t + 22, 0xB001, 4, 1, 2);
		ifdEntry(t + 34, 0xB002, 7, 32, 8 + 2 + 3 * 12 + 4);
		put32le(t + 46, 0);
		u8* e = t + 50;
		put32le(e, 0x20020002); put32le(e + 4, size1); put32le(e + 8, 0); put32le(e + 12, 0);   // principal, disparidad
		put32le(e + 16, 0x00020002); put32le(e + 20, size2); put32le(e + 24, off2); put32le(e + 28, 0);
	} else {
		put16le(t + 8, 2);
		ifdEntry(t + 10, 0xB000, 7, 4, 0); memcpy(t + 18, "0100", 4);
		ifdEntry(t + 22, 0xB101, 4, 1, 2);
		put32le(t + 34, 0);
	}
}

static int nextFileNum(const char* dir, const char* prefix) {
	int best = 0;
	size_t pl = strlen(prefix);
	DIR* d = opendir(dir);
	if (!d) return 1;
	struct dirent* e;
	while ((e = readdir(d))) {
		if (strncmp(e->d_name, prefix, pl)) continue;
		int n = atoi(e->d_name + pl);
		if (n > best) best = n;
	}
	closedir(d);
	return best + 1;
}

static bool writeFile(const char* path, const void* a, size_t na, const void* b, size_t nb) {
	FILE* f = fopen(path, "wb");
	if (!f) return false;
	bool ok = fwrite(a, 1, na, f) == na && (!nb || fwrite(b, 1, nb, f) == nb);
	fclose(f);
	return ok;
}

// Guarda la foto 3D (.MPO, en DCIM) y un PNG (en /3ds/Dibujo3D/fotos)
static bool exportPhoto(void) {
	mkdir("sdmc:/DCIM", 0777);
	mkdir(MPO_DIR, 0777);
	mkdir(SAVE_DIR, 0777);
	mkdir(EXPORT_DIR, 0777);
	int n = nextFileNum(MPO_DIR, "LSKD");
	int n2 = nextFileNum(EXPORT_DIR, "LS3D_");
	if (n2 > n) n = n2;
	if (n > 9999) return false;
	char path[96];
	bool ok = false;

	// PNG plano
	size_t pngLen = 0;
	u8* png = drawingPNG(&pngLen);
	if (png) {
		snprintf(path, sizeof(path), EXPORT_DIR "/LS3D_%04d.png", n);
		ok = writeFile(path, png, pngLen, NULL, 0);
		free(png);
	}
	if (!ok) return false;

	// MPO: dos JPEG 640x480 (ojo izquierdo y derecho), el lienzo escalado x1.6 y centrado
	const float sc = MPO_W / (float)CW;
	const int oy = (MPO_H - (int)(CH * sc)) / 2;
	u8* rgb = malloc(MPO_W * MPO_H * 3);
	if (!rgb) return false;
	unsigned long lenL = 0, lenR = 0;
	composeRGB(rgb, MPO_W, MPO_H, sc, 0, oy, PARALLAX * sc);
	u8* jl = encodeJPEG(rgb, MPO_W, MPO_H, &lenL);
	composeRGB(rgb, MPO_W, MPO_H, sc, 0, oy, -PARALLAX * sc);
	u8* jr = encodeJPEG(rgb, MPO_W, MPO_H, &lenR);
	free(rgb);
	ok = false;
	if (jl && jr && lenL > 4 && lenR > 4) {
		u8 app1[128], app2a[MPF_INDEX_LEN], app2b[MPF_ATTR_LEN];
		size_t a1 = exifApp1(app1);
		u32 size1 = 2 + a1 + MPF_INDEX_LEN + (lenL - 2);
		u32 size2 = 2 + MPF_ATTR_LEN + (lenR - 2);
		u32 tiffStart = 2 + a1 + 8;                  // las posiciones del índice cuentan desde el TIFF del MPF
		mpfApp2(app2a, true, size1, size2, size1 - tiffStart);
		mpfApp2(app2b, false, 0, 0, 0);
		MemBuf out = { 0 };
		static const u8 soi[2] = { 0xFF, 0xD8 };
		ok = memPut(&out, soi, 2) && memPut(&out, app1, a1) && memPut(&out, app2a, MPF_INDEX_LEN) && memPut(&out, jl + 2, lenL - 2) &&
		     memPut(&out, soi, 2) && memPut(&out, app2b, MPF_ATTR_LEN) && memPut(&out, jr + 2, lenR - 2);
		if (ok) {
			snprintf(path, sizeof(path), MPO_DIR "/LSKD%04d.MPO", n);
			ok = writeFile(path, out.p, out.n, NULL, 0);
		}
		free(out.p);
	}
	free(jl);
	free(jr);
	return ok;
}
