set -e; rm -f /home/claude/gg/build/GDGarage.asi; cd /home/claude/gg; SDK=/home/claude/se/Kerosene/sdk/vicehook; F="-std=c++17 -O2 -static -Wall -Wno-misleading-indentation -Wno-unused-function -Wno-class-memaccess -Wno-cast-function-type -DNOMINMAX -D_WIN32_WINNT=0x0A00 -I$SDK/inc -Isrc -Isrc/spawn"
x86_64-w64-mingw32-dlltool -d $SDK/ViceHook.def -l build/libViceHook.a
x86_64-w64-mingw32-g++ $F -mwindows src/aplicar.cpp -o build/GDGarage-Aplicar.exe
x86_64-w64-mingw32-g++ $F -shared src/GDGarage.cpp src/spawn/spawn.cpp build/libViceHook.a -lole32 -loleaut32 -lwindowscodecs -lgdi32 -luuid -o build/GDGarage.asi -s
ls -l build
