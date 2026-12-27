#!/usr/bin/env bash
# GD Garage - compila tudo para build/. No Git Bash ou MSYS2 (Windows), com o g++ do MinGW-w64.
#   codigo/build.sh            o mod (GDGarage.asi) e o GDGarage-Aplicar.exe
#   codigo/build.sh testes     compila e roda os testes
#   codigo/build.sh simulador  carrega o mod no vhsim (o simulador do ViceHook), sem o jogo
# VICEHOOK_SDK: a pasta SDK do ViceHook (padrao ../vicehook-0.31.0/zip/SDK, ao lado do repositorio). CXX: o compilador.
# GD_SPECS: arquivo de specs para ligar os .exe (so quando o g++ esta numa pasta com espaco no nome).
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
L=../ferramentas; [ -n "${CXX:-}" ] || { if [ -x "$L/winlibs/mingw64/bin/g++.exe" ]; then PATH="$(cd "$L/winlibs/mingw64/bin" && pwd):$PATH"; export PATH; fi; CXX=g++; }
SDK=${VICEHOOK_SDK:-../vicehook-0.31.0/zip/SDK}; SDK=${SDK//\\//}
if [ -z "${GD_SPECS+x}" ]; then GD_SPECS=; [ -f "$L/sem-manifesto.specs" ] && GD_SPECS=$L/sem-manifesto.specs; fi
EXE=(); [ -z "$GD_SPECS" ] || EXE=("-specs=$GD_SPECS")
F=(-std=c++17 -O2 -static -Wall -Wno-misleading-indentation -Wno-unused-function -Wno-class-memaccess -Wno-cast-function-type -DNOMINMAX -D_WIN32_WINNT=0x0A00 -Icodigo -Icodigo/spawn)
V=$(sed -n 's/.*kVersao = "\([^"]*\)".*/\1/p' codigo/GDGarage.cpp | head -1); mkdir -p build/obj
sdk() { [ -f "$SDK/inc/main.h" ] || { echo "Nao achei o SDK do ViceHook em: $SDK (defina VICEHOOK_SDK)" >&2; exit 1; }; }
PIDS=(); bg() { "$@" & PIDS+=($!); }
espera() { local e=0 p; for p in "${PIDS[@]}"; do wait "$p" || e=1; done; PIDS=(); [ $e = 0 ] || { echo "A compilacao falhou" >&2; exit 1; }; }
mod() {
    sdk; rm -f build/GDGarage.asi build/GDGarage-Aplicar.exe
    bg "$CXX" "${F[@]}" "-I$SDK/inc" -c codigo/GDGarage.cpp -o build/obj/GDGarage.o
    bg "$CXX" "${F[@]}" "-I$SDK/inc" -c codigo/spawn/spawn.cpp -o build/obj/spawn.o
    bg "$CXX" "${F[@]}" "-DGD_VERSAO=\"${V:-?}\"" -c codigo/aplicar.cpp -o build/obj/aplicar.o
    espera
    bg "$CXX" "${F[@]}" "${EXE[@]}" -mwindows build/obj/aplicar.o -o build/GDGarage-Aplicar.exe -s
    bg "$CXX" "${F[@]}" -shared build/obj/GDGarage.o build/obj/spawn.o "$SDK/lib/ViceHook.lib" -lole32 -loleaut32 -lwindowscodecs -lgdi32 -luuid -o build/GDGarage.asi -s
    espera; ls -l build/GDGarage.asi build/GDGarage-Aplicar.exe
}
testes() { "$CXX" "${F[@]}" "${EXE[@]}" testes/testes.cpp -o build/testes.exe; ./build/testes.exe "$@"; }
simulador() {
    sdk; [ -f build/GDGarage.asi ] || mod; mkdir -p build/vhsim/mods; local s=(-std=c++17 -O1 -static -w -DNOMINMAX -DWIN32_LEAN_AND_MEAN -include cstdint)
    bg "$CXX" "${s[@]}" -shared "$SDK/sim/vhsim.cpp" -o build/vhsim/ViceHook.dll
    bg "$CXX" "${s[@]}" "${EXE[@]}" "$SDK/sim/run.cpp" -o build/vhsim/vhsim.exe
    espera; rm -rf "build/vhsim/mods/GD Garage"; mkdir -p "build/vhsim/mods/GD Garage"; cp build/GDGarage.asi build/vhsim/mods/; cp pronto/catalogo.txt pronto/tunagem.txt pronto/encaixes.txt "build/vhsim/mods/GD Garage/"
    [ ! -d pronto/idiomas ] || cp -r pronto/idiomas "build/vhsim/mods/GD Garage/"
    if [ $# -gt 0 ]; then ./build/vhsim/vhsim.exe build/vhsim/mods/GDGarage.asi "$@"; return; fi
    # sem argumentos: o mod carrega, a tecla DELETE (0x2E) abre o menu, ele desenha, e o registro nao tem erro
    ./build/vhsim/vhsim.exe build/vhsim/mods/GDGarage.asi --quiet --ticks 5 --key 0x2E --ticks 15 --expect "called blockGameInput" --expect "called drawTextFont"
    local g=("build/vhsim/mods/GD Garage/logs/"gdgarage-*.log); [ -f "${g[0]}" ] || { echo "o mod nao criou o registro" >&2; exit 1; }
    if grep -a "| ERRO |" "${g[@]}"; then echo "o registro do mod tem erro" >&2; exit 1; fi
}
case "${1:-mod}" in
    mod) mod ;; testes) shift; testes "$@" ;; simulador) shift; simulador "$@" ;;
    *) echo "uso: codigo/build.sh [mod|testes|simulador]" >&2; exit 2 ;;
esac
