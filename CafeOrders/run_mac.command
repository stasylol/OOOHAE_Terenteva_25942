#!/bin/zsh
# Запуск приложения на macOS: двойной клик по этому файлу.
cd "$(dirname "$0")" || exit 1

if [ ! -x ./CafeOrders_mac ]; then
    echo "Исполняемый файл CafeOrders_mac не найден. Собираю из исходников..."
    c++ -std=c++17 -O2 src/main.cpp src/model.cpp src/storage.cpp -o CafeOrders_mac
    if [ $? -ne 0 ]; then
        echo
        echo "Сборка не удалась. Установите Command Line Tools: xcode-select --install"
        read -r "?Нажмите Enter, чтобы закрыть окно..."
        exit 1
    fi
fi

./CafeOrders_mac
echo
read -r "?Нажмите Enter, чтобы закрыть окно..."
