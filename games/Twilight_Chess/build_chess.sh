#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GAME="$(cd "$(dirname "$0")" && pwd)"
BUILD="$GAME/build"
OBJDIR="$BUILD/obj"
CC="${CC:-gcc}"
NM="${NM:-nm}"
SIZE="${SIZE:-size}"
PYTHON="${PYTHON:-python3}"

for TOOL in "$CC" "$NM" "$SIZE" "$PYTHON"; do
    command -v "$TOOL" >/dev/null 2>&1 || { echo "ERROR: Required tool not found: $TOOL"; exit 1; }
done

mkdir -p "$OBJDIR"

CFLAGS=(
    -m32
    -std=c99
    -ffreestanding
    -fno-builtin
    -fno-stack-protector
    -fno-pic
    -fno-pie
    -fno-asynchronous-unwind-tables
    -fno-unwind-tables
    -ffunction-sections
    -fdata-sections
    -O2
    -Wall
    -Wextra
    -Werror=implicit-function-declaration
    -mno-sse
    -mno-sse2
    -mno-mmx
    -mfpmath=387
    -I"$ROOT"
    -I"$ROOT/include"
    -I"$GAME"
    -I"$ROOT/games/Twilight_Chess"
)

GAME_SOURCES=(
    chess_pno.c chess_platform.c chess_input.c
    Atlas_Chess.c Atlas_Chess_palette.c
    chess_ai.c chess_game.c chess_intro_state.c chess_render.c
    ChessGameState.c GameStateManager.c config.c frame_time.c
    renderer_penetrizzel.c
    chess_network.c
    chess_audio.c
)

SHARED_SOURCES=(PNO_ABI.c font.c libc_compat.c math_utils.c)
SOURCES=()
for FILE in "${GAME_SOURCES[@]}"; do SOURCES+=("$ROOT/games/Twilight_Chess/$FILE"); done
for FILE in "${SHARED_SOURCES[@]}"; do SOURCES+=("$ROOT/$FILE"); done

for SOURCE in "${SOURCES[@]}"; do
    [[ -f "$SOURCE" ]] || { echo "ERROR: Missing source: $SOURCE"; exit 1; }
done

OBJECTS=()
for SOURCE in "${SOURCES[@]}"; do
    RELATIVE="${SOURCE#"$ROOT"/}"
    OBJECT="$OBJDIR/${RELATIVE//\//_}"
    OBJECT="${OBJECT%.c}.o"
    echo "[CC] $RELATIVE"
    "$CC" "${CFLAGS[@]}" -MMD -MP -c "$SOURCE" -o "$OBJECT"
    OBJECTS+=("$OBJECT")
done

"$CC" \
    -m32 \
    -nostdlib \
    -static \
    -no-pie \
    -Wl,-T,"$GAME/pno_chess.ld" -Wl,--emit-relocs -Wl,--gc-sections \
    -Wl,--build-id=none -Wl,--no-undefined -Wl,-Map,"$BUILD/Twilight_Chess.map" \
    "${OBJECTS[@]}" -lgcc -o "$BUILD/Twilight_Chess.elf"

"$NM" -u "$BUILD/Twilight_Chess.elf" > "$BUILD/unresolved.txt"
if [[ -s "$BUILD/unresolved.txt" ]]; then
    cat "$BUILD/unresolved.txt"
    echo "ERROR: Unresolved ELF symbols"
    exit 1
fi

"$PYTHON" "$GAME/pno_pack.py" "$BUILD/Twilight_Chess.elf" "$BUILD/chess.pno" --name chess.pno
"$SIZE" "$BUILD/Twilight_Chess.elf"
echo "ELF: $BUILD/Twilight_Chess.elf"
echo "PNO: $BUILD/chess.pno"
echo "MAP: $BUILD/Twilight_Chess.map"
