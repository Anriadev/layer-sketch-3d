"""Genera source/lang_strings.h a partir de tools/strings.py y valida las traducciones."""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from strings import LANGS, S  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
keys = list(S["es"].keys())
spec = re.compile(r"%[-+ 0#]*\d*(?:\.\d+)?[a-zA-Z%]")

errors = []
for lang in LANGS:
    d = S.get(lang)
    if d is None:
        errors.append(f"falta el idioma {lang}")
        continue
    for k in keys:
        if k not in d:
            errors.append(f"{lang}: falta {k}")
        elif spec.findall(d[k]) != spec.findall(S["es"][k]):
            errors.append(f"{lang}.{k}: {spec.findall(d[k])} != {spec.findall(S['es'][k])}")
    for k in d:
        if k not in S["es"]:
            errors.append(f"{lang}: clave desconocida {k}")
if errors:
    print("\n".join(errors))
    sys.exit(1)


def c_str(s):
    out = s.replace("\\", "\\\\").replace('"', '\\"')
    return '"' + out + '"'


lines = [
    "// Generado por tools/gen_lang.py a partir de tools/strings.py. No editar a mano.",
    "#pragma once",
    "",
    "typedef enum {",
]
lines += [f"\tS_{k}," for k in keys]
lines += ["\tS_COUNT", "} StrId;", "", f"#define LANG_COUNT {len(LANGS)}", "",
          "#ifdef LANG_IMPL", "static const char* const STRINGS[LANG_COUNT][S_COUNT] = {"]
for lang in LANGS:
    lines.append(f"\t{{ // {lang}")
    lines += [f"\t\t{c_str(S[lang][k])}," for k in keys]
    lines.append("\t},")
lines.append("};")
lines.append("#endif")

path = os.path.join(ROOT, "source", "lang_strings.h")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(lines) + "\n")
print(f"OK: {len(keys)} textos x {len(LANGS)} idiomas -> {path}")
