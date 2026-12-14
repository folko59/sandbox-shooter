#!/bin/sh
# Сборка VPK для PS Vita. Требуется установленный VitaSDK (переменная VITASDK).
set -e
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
make -C build
echo ""
echo "Готово! Файл для установки: build/SandboxShooter.vpk"
