#include "model.hpp"

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace cafe {

MenuItem::MenuItem(int id, std::string name, Money price)
    : id_(id), name_(std::move(name)), price_(price) {
    if (id <= 0 || name_.empty() || price <= 0 || price > maxPrice) {
        throw std::invalid_argument("Некорректная позиция меню.");
    }
}

Catalog::Catalog() {
    items_.push_back(std::make_unique<Dish>(1, "Паста с курицей", 39000));
    items_.push_back(std::make_unique<Dish>(2, "Салат овощной", 25000));
    items_.push_back(std::make_unique<Dish>(3, "Сырники", 28500));
    items_.push_back(std::make_unique<Drink>(4, "Капучино", 17950));
    items_.push_back(std::make_unique<Drink>(5, "Чай", 12000));
    items_.push_back(std::make_unique<Drink>(6, "Морс", 15500));
}

const MenuItem& Catalog::item(int id) const {
    for (const auto& entry : items_) {
        if (entry->id() == id) {
            return *entry;
        }
    }
    throw std::runtime_error("В меню нет позиции с таким кодом.");
}

std::string_view statusName(Status status) {
    switch (status) {
        case Status::New: return "Новый";
        case Status::Cooking: return "Готовится";
        case Status::Ready: return "Готов";
        case Status::Served: return "Выдан";
    }
    throw std::logic_error("Неизвестный статус.");
}

std::string formatMoney(Money amount) {
    return std::to_string(amount / 100) + "," +
           (amount % 100 < 10 ? "0" : "") + std::to_string(amount % 100) + " руб.";
}

Order::Order(int id) : id_(id) {
    if (id <= 0 || id > maxOrders) {
        throw std::invalid_argument("Недопустимый номер заказа.");
    }
}

void Order::requireEditable() const {
    if (status_ != Status::New) {
        throw std::runtime_error("Состав и скидку можно менять только у нового заказа.");
    }
}

void Order::addItem(const MenuItem& item, int quantity) {
    requireEditable();
    if (quantity < 1 || quantity > maxQuantity) {
        throw std::runtime_error("Количество должно быть от 1 до 99.");
    }
    for (auto& line : lines_) {
        if (line.itemId == item.id()) {
            if (line.quantity + quantity > maxQuantity) {
                throw std::runtime_error("Суммарное количество позиции превышает 99.");
            }
            line.quantity += quantity;
            return;
        }
    }
    lines_.push_back({item.id(), quantity, item.price()});
}

void Order::removeItem(int itemId) {
    requireEditable();
    const auto position = std::find_if(lines_.begin(), lines_.end(),
        [itemId](const OrderLine& line) { return line.itemId == itemId; });
    if (position == lines_.end()) {
        throw std::runtime_error("Этой позиции нет в заказе.");
    }
    lines_.erase(position);
}

void Order::setDiscount(int percent) {
    requireEditable();
    if (percent < 0 || percent > 100) {
        throw std::runtime_error("Скидка должна быть от 0 до 100 процентов.");
    }
    discount_ = percent;
}

void Order::advance() {
    switch (status_) {
        case Status::New:
            if (lines_.empty()) {
                throw std::runtime_error("Добавьте хотя бы одну позицию.");
            }
            status_ = Status::Cooking;
            break;
        case Status::Cooking:
            status_ = Status::Ready;
            break;
        case Status::Ready:
            status_ = Status::Served;
            break;
        case Status::Served:
            throw std::runtime_error("Заказ уже выдан.");
    }
}

Totals Order::totals() const {
    Money subtotal = 0;
    for (const auto& line : lines_) {
        subtotal += line.unitPrice * line.quantity;
    }
    const Money discount = (subtotal * discount_ + 50) / 100;
    return {subtotal, discount, subtotal - discount};
}

Order Order::restore(int id, Status status, int discount,
                     const std::vector<OrderLine>& lines, const Catalog& catalog) {
    Order order(id);
    order.setDiscount(discount);
    for (const auto& line : lines) {
        catalog.item(line.itemId);
        if (line.unitPrice < 1 || line.unitPrice > maxPrice ||
            line.quantity < 1 || line.quantity > maxQuantity) {
            throw std::runtime_error("Недопустимая цена или количество в заказе.");
        }
        const bool duplicate = std::any_of(order.lines_.begin(), order.lines_.end(),
            [&](const OrderLine& saved) { return saved.itemId == line.itemId; });
        if (duplicate) {
            throw std::runtime_error("Повторяющийся код позиции в заказе.");
        }
        order.lines_.push_back(line);
    }
    if (status != Status::New && lines.empty()) {
        throw std::runtime_error("Недопустимый состав заказа.");
    }
    order.status_ = status;
    return order;
}

std::string makeReceipt(const Order& order, const Catalog& catalog) {
    if (order.lines().empty()) {
        throw std::runtime_error("Чек пустого заказа недоступен.");
    }
    std::ostringstream result;
    result << (order.status() == Status::Served ? "ИТОГОВЫЙ ЧЕК" : "ПРЕДВАРИТЕЛЬНЫЙ ЧЕК")
           << " | Заказ №" << order.id() << "\nСтатус: " << statusName(order.status())
           << "\n----------------------------------------\n";
    for (const auto& line : order.lines()) {
        result << catalog.item(line.itemId).name() << ": " << line.quantity << " × "
               << formatMoney(line.unitPrice) << " = "
               << formatMoney(line.unitPrice * line.quantity) << '\n';
    }
    const auto totals = order.totals();
    result << "----------------------------------------\n"
           << "Сумма без скидки: " << formatMoney(totals.subtotal)
           << "\nСкидка (" << order.discount() << "%): " << formatMoney(totals.discount)
           << "\nК оплате: " << formatMoney(totals.payable) << '\n';
    return result.str();
}

} // namespace cafe
