#!/bin/zsh
cd "$(dirname "$0")" || exit 1

if [ -x ./build-qt/CafeOrdersGUI ]; then
  ./build-qt/CafeOrdersGUI
  exit $?
fi

if [ -x ./CafeOrdersGUI ]; then
  ./CafeOrdersGUI
  exit $?
fi

echo "GUI не собран. Нужен Qt6 (qtbase)."
echo "Сборка:"
echo "  cmake -S . -B build-qt -DCMAKE_PREFIX_PATH=$(brew --prefix qtbase 2>/dev/null || echo /opt/homebrew/opt/qtbase)"
echo "  cmake --build build-qt -j4"
echo
read -r "?Нажмите Enter, чтобы закрыть окно..."
