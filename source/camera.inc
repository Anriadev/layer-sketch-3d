// Foto de fondo: las dos cámaras de fuera se ven en 3D arriba mientras encuadras;
// al hacer la foto, la imagen pasa a ser una capa al fondo del dibujo.
// Se incluye desde main.c.

#define CAM_W 400
#define CAM_H 240
#define CAM_BYTES (CAM_W * CAM_H * 2)

static bool inCamera = false;
// Un hilo aparte espera cada imagen de la cámara y pide la siguiente al momento (como el
// escáner QR de FBI). Con la espera en el bucle principal, en la consola real muchas
// transferencias se cortaban y la vista previa salía negra o a trozos.
static u16* camRecv = NULL;              // donde escribe la cámara (DMA): izquierda y derecha
static u16* camBuf = NULL;               // última imagen completa de cada ojo
static u32 camUnit = 0;
static C3D_Tex camTex[2];
static C2D_Image camImg[2];
static bool camHaveFrame = false;
static s8 camExposure = 0;               // +/- brillo, con la cruceta arriba/abajo
static Thread camThread = NULL;
static Handle camCancel = 0;
static LightLock camLock;
static volatile bool camFresh[2];
static volatile int camFrames = 0;
static Tex3DS_SubTexture camSub = { CAM_W, CAM_H, 0.0f, 1.0f, (float)CAM_W / TEXW, 1.0f - (float)CAM_H / TEXH };

static void camThreadMain(void* arg) {
	(void)arg;
	Handle ev[5] = { camCancel, 0, 0, 0, 0 };   // cancelar, error cám. 1/2, imagen recibida 1/2
	CAMU_GetBufferErrorInterruptEvent(&ev[1], PORT_CAM1);
	CAMU_GetBufferErrorInterruptEvent(&ev[2], PORT_CAM2);
	bool restart = true;
	for (;;) {
		if (!ev[3]) CAMU_SetReceiving(&ev[3], camRecv, PORT_CAM1, CAM_BYTES, (s16)camUnit);
		if (!ev[4]) CAMU_SetReceiving(&ev[4], camRecv + CAM_W * CAM_H, PORT_CAM2, CAM_BYTES, (s16)camUnit);
		if (restart) {
			CAMU_ClearBuffer(PORT_BOTH);
			CAMU_SynchronizeVsyncTiming(SELECT_OUT1, SELECT_OUT2);
			CAMU_StartCapture(PORT_BOTH);
			restart = false;
		}
		s32 idx = -1;
		if (R_FAILED(svcWaitSynchronizationN(&idx, ev, 5, false, 1000000000LL))) continue;
		if (idx == 0) break;
		if (idx == 1 || idx == 2) {
			// imagen cortada: se descarta y se vuelve a empezar
			if (ev[idx + 2]) { svcCloseHandle(ev[idx + 2]); ev[idx + 2] = 0; }
			restart = true;
		} else if (idx == 3 || idx == 4) {
			int eye = idx - 3;
			svcCloseHandle(ev[idx]); ev[idx] = 0;
			u16* src = camRecv + eye * CAM_W * CAM_H;
			GSPGPU_InvalidateDataCache(src, CAM_BYTES);
			LightLock_Lock(&camLock);
			memcpy(camBuf + eye * CAM_W * CAM_H, src, CAM_BYTES);
			camFresh[eye] = true;
			camFrames++;
			LightLock_Unlock(&camLock);
		}
	}
	CAMU_StopCapture(PORT_BOTH);
	for (int i = 1; i < 5; i++) if (ev[i]) svcCloseHandle(ev[i]);
}

static void camFreeBuffers(void) {
	if (camRecv) linearFree(camRecv);
	free(camBuf);
	camRecv = NULL; camBuf = NULL;
}

static void camStop(void) {
	if (camThread) {
		svcSignalEvent(camCancel);
		threadJoin(camThread, U64_MAX);
		threadFree(camThread);
		camThread = NULL;
	}
	if (camCancel) { svcCloseHandle(camCancel); camCancel = 0; }
	CAMU_Activate(SELECT_NONE);
	camExit();
	C3D_TexDelete(&camTex[0]);
	C3D_TexDelete(&camTex[1]);
	camFreeBuffers();
	inCamera = false;
}

static void openCamera(void) {
	if (nLayers >= MAX_LAYERS) { errorToast(T(S_MAX_LAYERS_CAM)); return; }
	camRecv = linearAlloc(CAM_BYTES * 2);
	camBuf = malloc(CAM_BYTES * 2);
	if (!camRecv || !camBuf) { camFreeBuffers(); errorToast(T(S_NO_MEMORY)); return; }
	if (!C3D_TexInit(&camTex[0], TEXW, TEXH, GPU_RGB565)) { camFreeBuffers(); errorToast(T(S_NO_MEMORY)); return; }
	if (!C3D_TexInit(&camTex[1], TEXW, TEXH, GPU_RGB565)) { C3D_TexDelete(&camTex[0]); camFreeBuffers(); errorToast(T(S_NO_MEMORY)); return; }
	for (int i = 0; i < 2; i++) {
		memset(camTex[i].data, 0, TEXW * TEXH * 2);
		C3D_TexFlush(&camTex[i]);
		C3D_TexSetFilter(&camTex[i], GPU_LINEAR, GPU_LINEAR);
		camImg[i].tex = &camTex[i];
		camImg[i].subtex = &camSub;
	}
	memset(camBuf, 0, CAM_BYTES * 2);
	// La cámara escribe directo en memoria (DMA): que no queden datos viejos en la caché
	memset(camRecv, 0, CAM_BYTES * 2);
	GSPGPU_FlushDataCache(camRecv, CAM_BYTES * 2);
	if (R_FAILED(camInit())) {
		C3D_TexDelete(&camTex[0]); C3D_TexDelete(&camTex[1]);
		camFreeBuffers();
		errorToast(T(S_CAM_FAIL));
		return;
	}
	CAMU_SetSize(SELECT_OUT1_OUT2, SIZE_CTR_TOP_LCD, CONTEXT_A);
	CAMU_SetOutputFormat(SELECT_OUT1_OUT2, OUTPUT_RGB_565, CONTEXT_A);
	// Con poca luz la cámara baja a 5 fps para exponer más tiempo (como la app Cámara)
	CAMU_SetFrameRate(SELECT_OUT1_OUT2, FRAME_RATE_30_TO_5);
	CAMU_SetPhotoMode(SELECT_OUT1_OUT2, PHOTO_MODE_NORMAL);
	CAMU_SetBrightnessSynchronization(true);   // las dos cámaras con el mismo brillo
	camExposure = 0;
	CAMU_SetNoiseFilter(SELECT_OUT1_OUT2, true);
	CAMU_SetAutoExposure(SELECT_OUT1_OUT2, true);
	CAMU_SetAutoWhiteBalance(SELECT_OUT1_OUT2, true);
	CAMU_SetTrimming(PORT_CAM1, false);
	CAMU_SetTrimming(PORT_CAM2, false);
	CAMU_GetMaxBytes(&camUnit, CAM_W, CAM_H);
	CAMU_SetTransferBytes(PORT_BOTH, camUnit, CAM_W, CAM_H);
	CAMU_Activate(SELECT_OUT1_OUT2);

	LightLock_Init(&camLock);
	camFresh[0] = camFresh[1] = false;
	camFrames = 0;
	camHaveFrame = false;
	svcCreateEvent(&camCancel, RESET_ONESHOT);
	s32 prio = 0x30;
	svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
	camThread = threadCreate(camThreadMain, NULL, 0x4000, prio > 0x19 ? prio - 1 : prio, -1, false);
	if (!camThread) { camStop(); errorToast(T(S_CAM_FAIL)); return; }
	inCamera = true;
	overlay = OV_NONE;
	play(SND_OPEN);
}

// RGB565 lineal -> textura (en mosaico de 8x8), rápido: una tabla para el orden dentro del mosaico
static u8 camMorton[64];
static void camToTex(int eye) {
	if (!camMorton[1]) for (int i = 0; i < 64; i++) camMorton[i] = texIndex(i & 7, i >> 3);
	const u16* src = camBuf + eye * CAM_W * CAM_H;
	u16* t = (u16*)camTex[eye].data;
	for (int ty = 0; ty < CAM_H / 8; ty++)
		for (int tx = 0; tx < CAM_W / 8; tx++) {
			u16* tile = t + ((ty * (TEXW / 8) + tx) << 6);
			const u16* s0 = src + ty * 8 * CAM_W + tx * 8;
			for (int i = 0; i < 64; i++) tile[camMorton[i]] = s0[(i >> 3) * CAM_W + (i & 7)];
		}
	C3D_TexFlush(&camTex[eye]);
}

// Pasar a la pantalla las imágenes completas que haya dejado el hilo de la cámara
static void camPump(void) {
	if (!inCamera) return;
	for (int eye = 0; eye < 2; eye++) {
		if (!camFresh[eye]) continue;
		LightLock_Lock(&camLock);
		camToTex(eye);
		camFresh[eye] = false;
		LightLock_Unlock(&camLock);
	}
	if (camFrames > 2) camHaveFrame = true;   // las primeras salen negras mientras arranca
}

// La imagen de la cámara izquierda pasa a ser una capa nueva, al fondo
static void camTakePhoto(void) {
	if (!camHaveFrame) { play(SND_ERROR); return; }
	Layer* L = newLayer(MIN_DEPTH);
	if (!L) { errorToast(T(S_NO_MEMORY)); return; }
	const u16* src = camBuf;
	LightLock_Lock(&camLock);
	for (int y = 0; y < CH; y++)
		for (int x = 0; x < CW; x++) {
			u16 c = src[y * CAM_W + x];
			u32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
			L->px[y * CW + x] = ((r * 255 / 31) << 24) | ((g * 255 / 63) << 16) | ((b * 255 / 31) << 8) | 0xFF;
		}
	LightLock_Unlock(&camLock);
	uploadLayer(L);
	layers[nLayers++] = L;
	sortLayers();
	anyDrawn = true;
	unsaved = true;
	camStop();
	showToast(T(S_CAM_DONE));
	play(SND_OPEN);
}

static Rect camBtn(int i) { Rect r = { i == 0 ? 60 : 196, BAR_Y, i == 0 ? 130 : 64, 42 }; return r; }

static void drawCameraTop(int eye) {
	if (camHaveFrame) C2D_DrawImageAt(camImg[eye], 0, 0, 0.5f, NULL, 1.0f, 1.0f);
}

static void drawCameraBottom(void) {
	C2D_DrawRectSolid(0, 0, 0.5f, BOT_W, VIEW_H, C2D_Color32(0x20, 0x22, 0x2A, 0xFF));
	if (camHaveFrame) C2D_DrawImageAt(camImg[0], 0, 0, 0.5f, NULL, VIEW_S, VIEW_S);
	float w = textWidth(T(S_CAM_HINT), 0.42f) + 24;
	rrect((BOT_W - w) / 2, 6, w, 20, 10, C2D_Color32(0x30, 0x32, 0x3A, 0xFF), C2D_Color32(0x30, 0x32, 0x3A, 0xFF));
	drawTextFit(T(S_CAM_HINT), BOT_W / 2, 9, 0.42f, BOT_W - 30, C_WHITE, C2D_AlignCenter);
	C2D_DrawRectangle(0, VIEW_H, 0.5f, BOT_W, 240 - VIEW_H, C_BAR_T, C_BAR_T, C_BAR_B, C_BAR_B);
	C2D_DrawRectSolid(0, VIEW_H, 0.5f, BOT_W, 1, C2D_Color32(0xA8, 0xAA, 0xB2, 0xFF));
	button(camBtn(0), icons_camera_idx, T(S_CAM_TAKE), true, 2);
	button(camBtn(1), -1, T(S_BACK), false, 2);
	char ex[8];
	snprintf(ex, sizeof ex, "%+d", camExposure);
	rrect(272, BAR_Y + 8, 40, 26, 13, C2D_Color32(0x30, 0x32, 0x3A, 0xFF), C2D_Color32(0x30, 0x32, 0x3A, 0xFF));
	drawTextFit(ex, 292, BAR_Y + 13, 0.5f, 36, C_WHITE, C2D_AlignCenter);
}

static void cameraInput(u32 down, u32 up, touchPosition downPos, touchPosition lastTouch) {
	if (down & (KEY_B | KEY_START)) { camStop(); play(SND_CLOSE); return; }
	if (down & (KEY_A | KEY_L | KEY_R)) { camTakePhoto(); return; }
	if (down & (KEY_DUP | KEY_DDOWN)) {
		s8 e = camExposure + ((down & KEY_DUP) ? 1 : -1);
		if (e < -5 || e > 5) { play(SND_ERROR); return; }
		camExposure = e;
		CAMU_SetExposure(SELECT_OUT1_OUT2, e);
		play(SND_TICK);
		return;
	}
	if (!(up & KEY_TOUCH)) return;
	int x = lastTouch.px, y = lastTouch.py, ox = downPos.px, oy = downPos.py;
	if (hit(camBtn(0), x, y) && hit(camBtn(0), ox, oy)) camTakePhoto();
	else if (hit(camBtn(1), x, y) && hit(camBtn(1), ox, oy)) { camStop(); play(SND_CLOSE); }
}
