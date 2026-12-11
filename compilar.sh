#!/usr/bin/env bash
# Compila el juego y las herramientas de prueba.
# Uso (desde la raiz del proyecto):
#   ./compilar.sh              -> compila todo (juego, prueba, prueba2)
#   ./compilar.sh juego        -> solo el juego
#   ./compilar.sh prueba       -> editor de camara/modelo
#   ./compilar.sh prueba2      -> editor del area de juego
#   ./compilar.sh juego run    -> compila y ejecuta
#   DEBUG=1 ./compilar.sh      -> sin optimizar, con simbolos (-g)
#   RAYLIB=/ruta/a/raylib ./compilar.sh   -> raylib instalada a mano (con include/ y lib/)
set -euo pipefail
cd "$(dirname "$0")"

SRC=source
INC=headers
OUT=bin
OBJ=build
PROGRAMAS=(juego prueba prueba2)       # .c que contienen main()

OBJETIVO="${1:-all}"
EJECUTAR="${2:-}"

# ---- flags -------------------------------------------------------------
CC="${CC:-gcc}"
if [[ "${DEBUG:-0}" == "1" ]]; then OPT="-O1 -g"; else OPT="-O2"; fi
CFLAGS="-std=c11 $OPT -Wall -Wextra -Wno-unused-parameter -I$INC"

# ---- raylib ------------------------------------------------------------
LIBS=""
if [[ -n "${RAYLIB:-}" ]]; then
    CFLAGS+=" -I$RAYLIB/include"
    LIBS="-L$RAYLIB/lib -lraylib"
elif pkg-config --exists raylib 2>/dev/null; then
    CFLAGS+=" $(pkg-config --cflags raylib)"
    LIBS="$(pkg-config --libs raylib)"
else
    LIBS="-lraylib"
fi

case "$(uname -s)" in
    Darwin) LIBS+=" -framework IOKit -framework Cocoa -framework OpenGL" ;;
    MINGW*|MSYS*|CYGWIN*) LIBS+=" -lopengl32 -lgdi32 -lwinmm" ;;
    *)      LIBS+=" -lGL -lm -lpthread -ldl -lrt -lX11" ;;
esac

# ---- validar objetivo --------------------------------------------------
if [[ "$OBJETIVO" != "all" ]]; then
    ok=0; for p in "${PROGRAMAS[@]}"; do [[ "$p" == "$OBJETIVO" ]] && ok=1; done
    if [[ $ok -eq 0 ]]; then
        echo "Objetivo desconocido: '$OBJETIVO' (usa: all ${PROGRAMAS[*]})" >&2
        exit 1
    fi
    OBJETIVOS=("$OBJETIVO")
else
    OBJETIVOS=("${PROGRAMAS[@]}")
fi

mkdir -p "$OUT" "$OBJ"

# ---- modulos comunes (todo .c que no sea un programa con main) ----------
es_programa() { local b="$1"; for p in "${PROGRAMAS[@]}"; do [[ "$p" == "$b" ]] && return 0; done; return 1; }

MODULOS=()
for f in "$SRC"/*.c; do
    b="$(basename "$f" .c)"
    es_programa "$b" && continue
    o="$OBJ/$b.o"
    # recompila solo si el .c o algun header cambio
    if [[ ! -f "$o" || "$f" -nt "$o" || -n "$(find "$INC" -name '*.h' -newer "$o" -print -quit)" ]]; then
        echo "CC  $f"
        $CC $CFLAGS -c "$f" -o "$o"
    fi
    MODULOS+=("$o")
done

# ---- programas ---------------------------------------------------------
for p in "${OBJETIVOS[@]}"; do
    if [[ ! -f "$SRC/$p.c" ]]; then
        echo "AVISO: no existe $SRC/$p.c, se omite" >&2
        continue
    fi
    echo "CC  $SRC/$p.c"
    $CC $CFLAGS "$SRC/$p.c" "${MODULOS[@]}" -o "$OUT/$p" $LIBS
    echo "OK  -> $OUT/$p"
done

# ---- config.txt --------------------------------------------------------
if [[ ! -f assets/config.txt ]]; then
    echo "AVISO: falta assets/config.txt (ejecuta: python3 source/migrar_config.py assets  (o donde pongas migrar_config.py))" >&2
fi

# ---- ejecutar (desde la raiz, para que 'assets/' se encuentre) ----------
if [[ "$EJECUTAR" == "run" && "$OBJETIVO" != "all" ]]; then
    exec "./$OUT/$OBJETIVO"
fi
