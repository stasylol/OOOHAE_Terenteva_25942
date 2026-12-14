#include "storage.hpp"

#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace cafe {
namespace {

template <class Write>
void replaceFile(const std::filesystem::path& target, Write write) {
    auto temporary = target;
    temporary += ".tmp";
    bool opened = false;
    try {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("Не удалось открыть временный файл для записи.");
        }
        opened = true;
        write(output);
        output.close();
        if (!output) {
            throw std::runtime_error("Не удалось записать данные в файл.");
        }
#ifdef _WIN32
        const bool replaced = MoveFileExW(temporary.c_str(), target.c_str(),
                                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        const bool replaced = std::rename(temporary.c_str(), target.c_str()) == 0;
#endif
        if (!replaced) {
            throw std::runtime_error("Не удалось заменить файл. Проверьте права на запись.");
        }
    } catch (...) {
        if (opened) {
            std::error_code error;
            std::filesystem::remove(temporary, error);
        }
        throw;
    }
}

} // namespace

OrderStore::OrderStore(std::filesystem::path file) : file_(std::move(file)) {}

std::vector<Order> OrderStore::load(const Catalog& catalog) const {
    if (!std::filesystem::exists(file_)) {
        return {};
    }
    std::ifstream input(file_, std::ios::binary);
    std::string version;
    int count = 0;
    if (!(input >> version >> count) || version != "CAFE_ORDERS_V1" ||
        count < 0 || count > maxOrders) {
        throw std::runtime_error("Файл заказов недоступен, повреждён или имеет неизвестный формат.");
    }
    std::vector<Order> orders;
    orders.reserve(count);
    for (int expected = 1; expected <= count; ++expected) {
        int id = 0;
        int status = 0;
        int discount = 0;
        int lineCount = 0;
        if (!(input >> id >> status >> discount >> lineCount) || id != expected ||
            status < 0 || status > static_cast<int>(Status::Served) ||
            lineCount < 0 || static_cast<std::size_t>(lineCount) > catalog.items().size()) {
            throw std::runtime_error("Повреждена запись заказа.");
        }
        std::vector<OrderLine> lines(lineCount);
        for (auto& line : lines) {
            if (!(input >> line.itemId >> line.quantity >> line.unitPrice)) {
                throw std::runtime_error("Повреждена строка заказа.");
            }
        }
        orders.push_back(Order::restore(id, static_cast<Status>(status), discount, lines, catalog));
    }
    input >> std::ws;
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Файл заказов содержит лишние или недоступные данные.");
    }
    return orders;
}

void OrderStore::save(const std::vector<Order>& orders) const {
    replaceFile(file_, [&](std::ostream& output) {
        output << "CAFE_ORDERS_V1 " << orders.size() << '\n';
        for (const auto& order : orders) {
            output << order.id() << ' ' << static_cast<int>(order.status()) << ' '
                   << order.discount() << ' ' << order.lines().size() << '\n';
            for (const auto& line : order.lines()) {
                output << line.itemId << ' ' << line.quantity << ' ' << line.unitPrice << '\n';
            }
        }
    });
}

std::filesystem::path exportReceipt(const Order& order, const Catalog& catalog) {
    if (order.status() != Status::Served) {
        throw std::runtime_error("Экспорт итогового чека доступен после выдачи заказа.");
    }
    const auto receipt = makeReceipt(order, catalog);
    const std::filesystem::path directory = "receipts";
    std::filesystem::create_directories(directory);
    const auto target = directory / ("order_" + std::to_string(order.id()) + ".txt");
    replaceFile(target, [&](std::ostream& output) { output << receipt; });
    return target;
}

} // namespace cafe
