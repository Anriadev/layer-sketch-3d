// Idioma de la app: el mismo que tiene configurado la consola.
#pragma once
#include "lang_strings.h"

void langInit(void);
const char* T(StrId id);
const char* langCode(void);   // "es", "en", ...
