#include "model.hpp"
#include "storage.hpp"

#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

using namespace cafe;

struct EndOfInput {};

int askNumber(const char* prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) {
        throw EndOfInput{};
    }
    std::istringstream parser(line);
    int value = 0;
    char extra = 0;
    if (!(parser >> value) || (parser >> extra)) {
        throw std::runtime_error("Введите одно целое число.");
    }
    return value;
}

void showCatalog(const Catalog& catalog) {
    std::cout << "\nМЕНЮ КАФЕ\n";
    for (const auto& item : catalog.items()) {
        std::cout << item->id() << " | " << item->category() << " | "
                  << item->name() << " | " << formatMoney(item->price()) << '\n';
    }
}

void showOrders(const std::vector<Order>& orders) {
    if (orders.empty()) {
        std::cout << "Заказов пока нет.\n";
    }
    for (const auto& order : orders) {
        std::cout << "Заказ №" << order.id() << " | " << statusName(order.status())
                  << " | Строк: " << order.lines().size() << " | К оплате: "
                  << formatMoney(order.totals().payable) << '\n';
    }
}

class CafeApp {
public:
    CafeApp() : orders_(store_.load(catalog_)) {}

    void run() {
        while (true) {
            std::cout << "\nУЧЁТ ЗАКАЗОВ В КАФЕ\n"
                         "1. Меню кафе\n2. Создать заказ\n3. Добавить позицию\n"
                         "4. Удалить позицию\n5. Установить скидку\n6. Список заказов\n"
                         "7. Следующий статус\n8. Показать чек\n9. Сохранить итоговый чек\n"
                         "0. Выход\n";
            try {
                const int command = askNumber("Команда: ");
                if (command == 0) {
                    return;
                }
                execute(command);
            } catch (const std::exception& error) {
                std::cout << "Ошибка: " << error.what() << '\n';
            }
        }
    }

private:
    std::size_t selectOrder() const {
        if (orders_.empty()) {
            throw std::runtime_error("Сначала создайте заказ.");
        }
        const int id = askNumber("Номер заказа: ");
        if (id < 1 || static_cast<std::size_t>(id) > orders_.size()) {
            throw std::runtime_error("Заказ с таким номером не найден.");
        }
        return static_cast<std::size_t>(id - 1);
    }

    void commit(std::vector<Order> updated) {
        store_.save(updated);
        orders_.swap(updated);
    }

    template <class Change>
    void changeOrder(std::size_t index, Change change) {
        auto updated = orders_;
        change(updated[index]);
        commit(std::move(updated));
    }

    void execute(int command) {
        switch (command) {
            case 1:
                showCatalog(catalog_);
                break;
            case 2: {
                auto updated = orders_;
                const int id = static_cast<int>(updated.size()) + 1;
                updated.emplace_back(id);
                commit(std::move(updated));
                std::cout << "Создан заказ №" << id << ".\n";
                break;
            }
            case 3: {
                const auto index = selectOrder();
                showCatalog(catalog_);
                const auto& item = catalog_.item(askNumber("Код позиции: "));
                const int quantity = askNumber("Количество: ");
                changeOrder(index, [&](Order& order) { order.addItem(item, quantity); });
                std::cout << "Позиция добавлена.\n";
                break;
            }
            case 4: {
                const auto index = selectOrder();
                const int id = askNumber("Код позиции: ");
                changeOrder(index, [&](Order& order) { order.removeItem(id); });
                std::cout << "Позиция удалена.\n";
                break;
            }
            case 5: {
                const auto index = selectOrder();
                const int percent = askNumber("Скидка, %: ");
                changeOrder(index, [&](Order& order) { order.setDiscount(percent); });
                std::cout << "Скидка установлена.\n";
                break;
            }
            case 6:
                showOrders(orders_);
                break;
            case 7: {
                const auto index = selectOrder();
                changeOrder(index, [](Order& order) { order.advance(); });
                std::cout << "Статус: " << statusName(orders_[index].status()) << '\n';
                break;
            }
            case 8:
                std::cout << '\n' << makeReceipt(orders_[selectOrder()], catalog_);
                break;
            case 9: {
                const auto path = exportReceipt(orders_[selectOrder()], catalog_);
                std::cout << "Чек сохранён: " << path.generic_string() << '\n';
                break;
            }
            default:
                throw std::runtime_error("Выберите команду от 0 до 9.");
        }
    }

    Catalog catalog_;
    OrderStore store_{"orders.db"};
    std::vector<Order> orders_;
};

} // namespace

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        CafeApp app;
        app.run();
    } catch (const EndOfInput&) {
        std::cout << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Не удалось запустить приложение: " << error.what() << '\n';
        return 1;
    }
}
