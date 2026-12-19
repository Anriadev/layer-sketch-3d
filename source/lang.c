#include <3ds.h>
#define LANG_IMPL
#include "lang.h"

static int lang = CFG_LANGUAGE_EN;

void langInit(void) {
#ifdef FORCE_LANG
	lang = FORCE_LANG;          // para probar un idioma concreto en el emulador
#else
	u8 l = CFG_LANGUAGE_EN;
	if (R_SUCCEEDED(cfguInit())) {
		if (R_FAILED(CFGU_GetSystemLanguage(&l))) l = CFG_LANGUAGE_EN;
		cfguExit();
	}
	lang = l < LANG_COUNT ? l : CFG_LANGUAGE_EN;   // idioma desconocido: inglés
#endif
}

const char* T(StrId id) {
	const char* s = STRINGS[lang][id];
	return s && s[0] ? s : STRINGS[CFG_LANGUAGE_EN][id];
}

const char* langCode(void) {
	static const char* codes[LANG_COUNT] = { "ja", "en", "fr", "de", "it", "es", "zh", "ko", "nl", "pt", "ru", "tw" };
	return codes[lang];
}
