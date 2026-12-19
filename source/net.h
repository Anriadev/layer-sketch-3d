// Red de Layer Sketch 3D: peticiones HTTPS al servidor de la comunidad en un hilo aparte.
#pragma once
#include <3ds.h>
#include <stdbool.h>
#include <stddef.h>

#define SERVER_URL "https://dibujo3d.dibujo3d-server.workers.dev"

typedef enum {
	NJ_NONE, NJ_LIST, NJ_THUMB, NJ_DATA, NJ_STAR, NJ_REPORT, NJ_DELETE, NJ_UPLOAD, NJ_CHALLENGE
} NetJobType;

typedef struct {
	NetJobType type;
	int tag;                 // libre para quien la pide (p. ej. índice de la miniatura)
	char path[160];          // ruta tras SERVER_URL
	bool post;
	// Subida: datos sin comprimir; el hilo los comprime
	u8* rawThumb; size_t rawThumbLen;
	u8* rawData; size_t rawDataLen;
	u8* rawPng; size_t rawPngLen;   // vista previa 400x240 ya en PNG (para los enlaces)
	char title[400];         // ya codificado para URL
	char challenge[16];      // reto semanal al que se envía ("" = ninguno)
	int remixOf;             // id del dibujo original si es un remix
	// Resultado
	bool ok;
	long status;
	char err[96];
	u8* resp; size_t respLen;     // respuesta (descomprimida si es THUMB o DATA)
} NetJob;

bool netInit(void);
void netExit(void);
bool netBusy(void);
// Lanza un trabajo (copia la estructura). Devuelve false si ya hay uno en marcha.
bool netStart(const NetJob* job);
// Si terminó un trabajo, lo copia en *out (el llamador libera out->resp) y devuelve true.
bool netPoll(NetJob* out);
// Progreso de la subida en curso (0..1)
float netProgress(void);

const char* netConsoleName(void);
void netUrlEncode(const char* s, char* out, size_t sz);

// Código secreto de la consola en Sketch Plaza (32 caracteres hex)
const char* netToken(void);
// Usa otro código (admite guiones/espacios y mayúsculas). false si no es válido.
bool netSetToken(const char* code);
