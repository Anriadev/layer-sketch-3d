#include "net.h"
#include "lang.h"
#include <curl/curl.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <zlib.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "cacert_bin.h"   // certificados raíz de Mozilla (data/cacert.bin)

#define SOC_BUFSZ 0x100000
#define TOKEN_FILE "sdmc:/3ds/Dibujo3D/token.txt"
#define MAX_RESP (4 * 1024 * 1024)
#define CA_FILE "sdmc:/3ds/Dibujo3D/cacert.pem"

static u32* socBuf = NULL;
static bool ready = false;
static Thread worker;
static LightEvent evStart;
static volatile bool quitting = false;
static volatile int state = 0;      // 0 libre, 1 trabajando, 2 terminado
static NetJob job;
static volatile float progress = 0;
static char token[33] = "";
static char nameEnc[96] = "";
static char nameUtf8[64] = "Anónimo";

// ------------------------------------------------------------ identidad
static void loadToken(void) {
	FILE* f = fopen(TOKEN_FILE, "r");
	if (f) {
		if (fread(token, 1, 32, f) == 32) token[32] = 0; else token[0] = 0;
		fclose(f);
		bool okHex = token[0] != 0;
		for (int i = 0; i < 32 && okHex; i++) okHex = (token[i] >= '0' && token[i] <= '9') || (token[i] >= 'a' && token[i] <= 'f');
		if (okHex) return;
	}
	u8 rnd[16];
	bool got = false;
	if (R_SUCCEEDED(psInit())) {
		got = R_SUCCEEDED(PS_GenerateRandomBytes(rnd, sizeof(rnd)));
		psExit();
	}
	if (!got) {
		u64 t = svcGetSystemTick() ^ osGetTime();
		for (int i = 0; i < 16; i++) { t = t * 6364136223846793005ULL + 1442695040888963407ULL; rnd[i] = t >> 56; }
	}
	for (int i = 0; i < 16; i++) sprintf(token + i * 2, "%02x", rnd[i]);
	mkdir("sdmc:/3ds", 0777);
	mkdir("sdmc:/3ds/Dibujo3D", 0777);
	f = fopen(TOKEN_FILE, "w");
	if (f) { fwrite(token, 1, 32, f); fclose(f); }
}

const char* netToken(void) {
	if (!token[0]) loadToken();
	return token;
}

bool netSetToken(const char* code) {
	char t[33];
	int n = 0;
	for (const char* p = code; *p; p++) {
		char c = *p;
		if (c >= 'A' && c <= 'F') c += 32;
		if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) { if (n == 32) return false; t[n++] = c; }
		else if (c != '-' && c != ' ') return false;
	}
	if (n != 32) return false;
	t[32] = 0;
	mkdir("sdmc:/3ds", 0777);
	mkdir("sdmc:/3ds/Dibujo3D", 0777);
	FILE* f = fopen(TOKEN_FILE, "w");
	if (!f) return false;
	bool ok = fwrite(t, 1, 32, f) == 32;
	fclose(f);
	if (ok) memcpy(token, t, 33);
	return ok;
}

void netUrlEncode(const char* s, char* out, size_t sz) {
	size_t o = 0;
	for (; *s && o + 4 < sz; s++) {
		u8 c = *s;
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')
			out[o++] = c;
		else o += sprintf(out + o, "%%%02X", c);
	}
	out[o] = 0;
}

static void loadName(void) {
	if (R_SUCCEEDED(cfguInit())) {
		u16 name[14];
		memset(name, 0, sizeof(name));
		if (R_SUCCEEDED(CFGU_GetConfigInfoBlk2(0x1C, 0x000A0000, name))) {
			u8 out[64] = { 0 };
			ssize_t l = utf16_to_utf8(out, name, sizeof(out) - 1);
			if (l > 0) { out[l] = 0; snprintf(nameUtf8, sizeof(nameUtf8), "%s", (char*)out); }
		}
		cfguExit();
	}
	netUrlEncode(nameUtf8, nameEnc, sizeof(nameEnc));
}

const char* netConsoleName(void) { return nameUtf8; }

// ------------------------------------------------------------ HTTP
// El reloj de la 3DS va en hora local (no UTC): en América queda varias horas
// "atrás" y un certificado recién renovado parecería aún no válido. Solo se
// tolera ese caso; la cadena se sigue verificando y los vencidos se rechazan.
static int verifyCb(void* ud, mbedtls_x509_crt* crt, int depth, uint32_t* flags) {
	(void)ud; (void)crt; (void)depth;
	*flags &= ~MBEDTLS_X509_BADCERT_FUTURE;
	return 0;
}

static CURLcode sslCtx(CURL* c, void* sslctx, void* ud) {
	(void)c; (void)ud;
	mbedtls_ssl_conf_verify((mbedtls_ssl_config*)sslctx, verifyCb, NULL);
	return CURLE_OK;
}

typedef struct { u8* p; size_t n, cap; } Buf;

static size_t onData(char* ptr, size_t size, size_t nmemb, void* ud) {
	Buf* b = ud;
	size_t add = size * nmemb;
	if (b->n + add > MAX_RESP) return 0;
	if (b->n + add > b->cap) {
		size_t nc = b->cap ? b->cap * 2 : 16384;
		while (nc < b->n + add) nc *= 2;
		u8* np = realloc(b->p, nc);
		if (!np) return 0;
		b->p = np;
		b->cap = nc;
	}
	memcpy(b->p + b->n, ptr, add);
	b->n += add;
	return add;
}

static int onProgress(void* ud, curl_off_t dlt, curl_off_t dln, curl_off_t ult, curl_off_t uln) {
	(void)ud; (void)dlt; (void)dln;
	if (ult > 0) progress = (float)uln / ult;
	return quitting ? 1 : 0;
}

static bool request(NetJob* j, const u8* body, size_t bodyLen, Buf* out) {
	CURL* c = curl_easy_init();
	if (!c) { snprintf(j->err, sizeof(j->err), "%s", T(S_NET_INIT_FAIL)); return false; }
	char url[256], h1[64], h2[128], h3[420], h4[48], h5[48];
	snprintf(url, sizeof(url), "%s%s", SERVER_URL, j->path);
	snprintf(h1, sizeof(h1), "X-Token: %s", token);
	snprintf(h2, sizeof(h2), "X-Name: %s", nameEnc);
	snprintf(h3, sizeof(h3), "X-Title: %s", j->title);
	struct curl_slist* hs = NULL;
	hs = curl_slist_append(hs, h1);
	hs = curl_slist_append(hs, h2);
	if (j->type == NJ_UPLOAD) {
		hs = curl_slist_append(hs, h3);
		hs = curl_slist_append(hs, "Content-Type: application/octet-stream");
		if (j->challenge[0]) { snprintf(h4, sizeof(h4), "X-Challenge: %s", j->challenge); hs = curl_slist_append(hs, h4); }
		if (j->remixOf > 0) { snprintf(h5, sizeof(h5), "X-Remix: %d", j->remixOf); hs = curl_slist_append(hs, h5); }
	}
	struct curl_blob ca = { (void*)cacert_bin, cacert_bin_size, CURL_BLOB_NOCOPY };

	char ebuf[CURL_ERROR_SIZE] = "";
	curl_easy_setopt(c, CURLOPT_ERRORBUFFER, ebuf);
	curl_easy_setopt(c, CURLOPT_URL, url);
	curl_easy_setopt(c, CURLOPT_SSL_CTX_FUNCTION, sslCtx);
	curl_easy_setopt(c, CURLOPT_HTTPHEADER, hs);
	curl_easy_setopt(c, CURLOPT_USERAGENT, "LayerSketch3D/1.0 (Nintendo 3DS)");
	if (curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca) != CURLE_OK) {
		// Si esta versión de curl no acepta certificados en memoria, usar un archivo en la SD
		static bool written = false;
		if (!written) {
			FILE* f = fopen(CA_FILE, "wb");
			if (f) { fwrite(cacert_bin, 1, cacert_bin_size, f); fclose(f); written = true; }
		}
		curl_easy_setopt(c, CURLOPT_CAINFO, CA_FILE);
	}
	curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
	curl_easy_setopt(c, CURLOPT_TIMEOUT, 120L);
	curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, onData);
	curl_easy_setopt(c, CURLOPT_WRITEDATA, out);
	curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, onProgress);
	curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 65536L);
	if (j->post) {
		curl_easy_setopt(c, CURLOPT_POST, 1L);
		curl_easy_setopt(c, CURLOPT_POSTFIELDS, body ? (const char*)body : "");
		curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)(body ? bodyLen : 0));
	}
	CURLcode rc = curl_easy_perform(c);
	curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &j->status);
	curl_slist_free_all(hs);
	curl_easy_cleanup(c);
	if (rc != CURLE_OK) {
		FILE* lf = fopen("sdmc:/3ds/Dibujo3D/red.log", "a");
		if (lf) { fprintf(lf, "%s -> %d %s\n", j->path, (int)rc, ebuf); fclose(lf); }
		if (rc == CURLE_COULDNT_RESOLVE_HOST || rc == CURLE_COULDNT_CONNECT) snprintf(j->err, sizeof(j->err), "%s", T(S_E_NO_INTERNET));
		else if (rc == CURLE_OPERATION_TIMEDOUT) snprintf(j->err, sizeof(j->err), "%s", T(S_E_TIMEOUT));
		else if (rc == CURLE_PEER_FAILED_VERIFICATION || rc == CURLE_SSL_CACERT_BADFILE) snprintf(j->err, sizeof(j->err), "%s", T(S_E_INSECURE));
		else snprintf(j->err, sizeof(j->err), T(S_E_NET_FMT), (int)rc);
		return false;
	}
	return true;
}

// Respuestas de texto: "OK\t..." o "ER\t<código>\t<mensaje en español>".
// El código se traduce al idioma de la consola.
static const struct { const char* code; StrId str; } SERVER_ERRORS[] = {
	{ "noid", S_E_SRV_NOID }, { "banned", S_E_SRV_BANNED }, { "limit", S_E_SRV_LIMIT },
	{ "toobig", S_E_SRV_TOOBIG }, { "invalid", S_E_SRV_INVALID }, { "notfound", S_E_SRV_NOTFOUND },
	{ "notyours", S_E_SRV_NOTYOURS }, { "error", S_E_SRV_ERROR },
};

static bool checkText(NetJob* j, Buf* b) {
	if (b->n >= 2 && b->p[0] == 'O' && b->p[1] == 'K') return true;
	if (b->n > 3 && b->p[0] == 'E' && b->p[1] == 'R') {
		char code[16] = "";
		size_t i = 0;
		for (size_t k = 3; k < b->n && i < sizeof(code) - 1 && b->p[k] != '\t' && b->p[k] != '\n'; k++) code[i++] = b->p[k];
		code[i] = 0;
		for (size_t e = 0; e < sizeof(SERVER_ERRORS) / sizeof(SERVER_ERRORS[0]); e++)
			if (strcmp(code, SERVER_ERRORS[e].code) == 0) { snprintf(j->err, sizeof(j->err), "%s", T(SERVER_ERRORS[e].str)); return false; }
		snprintf(j->err, sizeof(j->err), "%s", T(S_E_SRV_ERROR));
	} else snprintf(j->err, sizeof(j->err), T(S_E_UNEXPECTED_FMT), (int)j->status);
	return false;
}

static void perform(NetJob* j) {
	Buf b = { 0 };
	j->ok = false;
	j->err[0] = 0;
	j->resp = NULL;
	j->respLen = 0;
	progress = 0;

	if (j->type == NJ_UPLOAD) {
		// Cuerpo "D3DV": miniatura (zlib), vista previa (PNG) y dibujo (zlib)
		//   "D3DV" u32 lenMiniatura, miniatura, u32 lenPng, png, dibujo
		uLongf tz = compressBound(j->rawThumbLen), dz = compressBound(j->rawDataLen);
		u32 pz = j->rawPng ? j->rawPngLen : 0;
		u8* body = malloc(12 + tz + pz + dz);
		if (!body) { snprintf(j->err, sizeof(j->err), "%s", T(S_NO_MEMORY)); goto done; }
		if (compress2(body + 8, &tz, j->rawThumb, j->rawThumbLen, 9) != Z_OK) {
			free(body);
			snprintf(j->err, sizeof(j->err), "%s", T(S_E_COMPRESS));
			goto done;
		}
		u8* q = body + 8 + tz;
		memcpy(q, &pz, 4);
		if (pz) memcpy(q + 4, j->rawPng, pz);
		q += 4 + pz;
		if (compress2(q, &dz, j->rawData, j->rawDataLen, 6) != Z_OK) {
			free(body);
			snprintf(j->err, sizeof(j->err), "%s", T(S_E_COMPRESS));
			goto done;
		}
		memcpy(body, "D3DV", 4);
		u32 t32 = tz;
		memcpy(body + 4, &t32, 4);
		bool ok = request(j, body, (q - body) + dz, &b);
		free(body);
		if (ok) j->ok = checkText(j, &b);
		goto done;
	}

	if (!request(j, NULL, 0, &b)) goto done;
	if (j->type == NJ_THUMB || j->type == NJ_DATA) {
		if (j->status != 200) { snprintf(j->err, sizeof(j->err), T(S_E_UNAVAILABLE_FMT), (int)j->status); goto done; }
		uLongf cap = j->type == NJ_THUMB ? 100 * 60 * 4 : 8 + 6 * (4 + 400 * 240 * 4);
		u8* out = malloc(cap);
		if (!out) { snprintf(j->err, sizeof(j->err), "%s", T(S_NO_MEMORY)); goto done; }
		uLongf len = cap;
		if (uncompress(out, &len, b.p, b.n) != Z_OK) { free(out); snprintf(j->err, sizeof(j->err), "%s", T(S_E_DAMAGED)); goto done; }
		j->resp = out;
		j->respLen = len;
		j->ok = true;
		goto done;
	}
	j->ok = checkText(j, &b);
	if (j->ok) {
		// devolver el texto terminado en NUL
		u8* t = malloc(b.n + 1);
		if (t) { memcpy(t, b.p, b.n); t[b.n] = 0; j->resp = t; j->respLen = b.n; }
	}
done:
	free(b.p);
	free(j->rawThumb);
	free(j->rawData);
	free(j->rawPng);
	j->rawThumb = j->rawData = j->rawPng = NULL;
}

static void workerMain(void* arg) {
	(void)arg;
	while (!quitting) {
		LightEvent_Wait(&evStart);
		if (quitting) break;
		perform(&job);
		state = 2;
	}
}

// ------------------------------------------------------------ API pública
bool netInit(void) {
	loadToken();
	loadName();
	socBuf = memalign(0x1000, SOC_BUFSZ);
	if (!socBuf || R_FAILED(socInit(socBuf, SOC_BUFSZ))) { free(socBuf); socBuf = NULL; return false; }
	curl_global_init(CURL_GLOBAL_DEFAULT);
	LightEvent_Init(&evStart, RESET_ONESHOT);
	s32 prio = 0x30;
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	worker = threadCreate(workerMain, NULL, 64 * 1024, prio + 1, -2, false);
	ready = worker != NULL;
	return ready;
}

void netExit(void) {
	if (worker) {
		quitting = true;
		LightEvent_Signal(&evStart);
		threadJoin(worker, 5ULL * 1000 * 1000 * 1000);
		threadFree(worker);
		worker = NULL;
	}
	if (socBuf) {
		curl_global_cleanup();
		socExit();
		free(socBuf);
		socBuf = NULL;
	}
	ready = false;
}

bool netBusy(void) { return state != 0; }

bool netStart(const NetJob* j) {
	if (!ready || state != 0) return false;
	job = *j;
	state = 1;
	LightEvent_Signal(&evStart);
	return true;
}

bool netPoll(NetJob* out) {
	if (state != 2) return false;
	*out = job;
	state = 0;
	return true;
}

float netProgress(void) { return progress; }
