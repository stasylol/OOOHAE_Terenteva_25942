#!/bin/zsh
# Автоматический прогон демонстрационного сценария.
# Нужен как страховка: если что-то пойдёт не так при ручном показе,
# можно запустить этот файл и показать весь сценарий одной командой.
# Данные пишутся во временную папку, рабочие orders.db и receipts не затрагиваются.

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
BIN="$PROJECT_DIR/CafeOrders_mac"

if [ ! -x "$BIN" ]; then
    echo "Не найден $BIN"
    exit 1
fi

DEMO_DIR="$(mktemp -d "${TMPDIR:-/tmp}/cafe_demo.XXXXXX")"
cd "$DEMO_DIR" || exit 1

echo "Демонстрационная папка: $DEMO_DIR"
echo
echo "Сценарий: заказ №1, паста 1 шт., капучино 2 шт., скидка 10%,"
echo "три перехода статуса, экспорт чека и повторный запуск."
echo

printf '2\n3\n1\n1\n1\n3\n1\n4\n2\n5\n1\n10\n8\n1\n7\n1\n7\n1\n7\n1\n9\n1\n6\n0\n' | "$BIN"

echo
echo "----- orders.db -----"
cat orders.db

echo
echo "----- receipts/order_1.txt -----"
cat receipts/order_1.txt

echo
echo "----- повторный запуск: список заказов -----"
printf '6\n8\n1\n0\n' | "$BIN" | grep -E 'Заказ №|Статус:|Сумма|Скидка|К оплате|ИТОГОВЫЙ'

echo
echo "Готово. Демонстрационные файлы лежат в:"
echo "$DEMO_DIR"
