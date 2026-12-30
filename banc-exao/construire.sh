#!/usr/bin/env bash
# Prépare les copies des croquis et des programmes, puis compile les croquis (arduino-cli requis).
#   banc-exao/construire.sh DOSSIER_MICROPYTHON_STEAMI_SAMPLE ZIP_JACDAC_MPY
# Seuls changements : essai.h inclus par releve.h, et PERIODE_S à 60 s (au lieu de 600) dans
# station-meteo et assechement-sol. arrosage garde tous ses réglages.
set -euo pipefail
ici="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
racine="$ici/.."
sample="$1"
zip="$2"
travail="$(mktemp -d)"
trap 'rm -rf "${travail:?}"' EXIT
only=()
for c in temps-reaction acceleration-corps station-meteo assechement-sol arrosage; do
    cp -r "$racine/examples/exao/$c" "$travail/$c.src"
    mkdir -p "$travail/exemples/exao"
    mv "$travail/$c.src" "$travail/exemples/exao/$c"
    d="$travail/exemples/exao/$c"
    cp "$ici/essai.h" "$d/"
    for h in releve.h suivi.h; do
        [ -f "$d/$h" ] && sed -i '1i #include "essai.h"' "$d/$h"
    done
    if [ "$c" = station-meteo ] || [ "$c" = assechement-sol ]; then
        sed -i 's/PERIODE_S = 600;/PERIODE_S = 60;/' "$d/$c.ino"
        grep -q 'PERIODE_S = 60;' "$d/$c.ino"
    fi
    only+=(--only "exao/$c")
    p="$ici/mp/$c"
    [ "$c" = arrosage ] && { mkdir -p "$p"; cp "$sample/examples/exao/$c/releve.py" "$p/"; continue; }
    rm -rf "${p:?}"
    mkdir -p "$p"
    cp "$sample/examples/exao/$c"/*.py "$p/"
    unzip -qjo "$zip" 'jacdac_envsensor.mpy' 'jacdac_lightsensor.mpy' 'jacdac_magnetsensor.mpy' \
        'jacdac_moisturesensor.mpy' -d "$p"
    if [ "$c" = station-meteo ] || [ "$c" = assechement-sol ]; then
        sed -i 's/^PERIODE_S = 600 /PERIODE_S = 60 /' "$p/main.py"
        grep -q '^PERIODE_S = 60 ' "$p/main.py"
    fi
done
"$racine/scripts/compile-examples.sh" "$travail/bin" --examples "$travail/exemples" "${only[@]}"
mkdir -p "$ici/bin"
cp "$travail"/bin/exao/*.bin "$ici/bin/"
