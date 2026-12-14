#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace cafe {

using Money = std::int64_t;
inline constexpr int maxQuantity = 99;
inline constexpr int maxOrders = 10000;
inline constexpr Money maxPrice = 100000000;

class MenuItem {
public:
    MenuItem(int id, std::string name, Money price);
    virtual ~MenuItem() = default;
    int id() const { return id_; }
    const std::string& name() const { return name_; }
    Money price() const { return price_; }
    virtual std::string_view category() const = 0;

private:
    int id_;
    std::string name_;
    Money price_;
};

class Dish final : public MenuItem {
public:
    using MenuItem::MenuItem;
    std::string_view category() const override { return "Блюдо"; }
};

class Drink final : public MenuItem {
public:
    using MenuItem::MenuItem;
    std::string_view category() const override { return "Напиток"; }
};

class Catalog {
public:
    Catalog();
    const auto& items() const { return items_; }
    const MenuItem& item(int id) const;

private:
    std::vector<std::unique_ptr<const MenuItem>> items_;
};

enum class Status { New, Cooking, Ready, Served };
std::string_view statusName(Status status);
std::string formatMoney(Money amount);

struct OrderLine {
    int itemId;
    int quantity;
    Money unitPrice;
};

struct Totals {
    Money subtotal;
    Money discount;
    Money payable;
};

class Order {
public:
    explicit Order(int id);
    int id() const { return id_; }
    Status status() const { return status_; }
    int discount() const { return discount_; }
    const auto& lines() const { return lines_; }

    void addItem(const MenuItem& item, int quantity);
    void removeItem(int itemId);
    void setDiscount(int percent);
    void advance();
    Totals totals() const;

    static Order restore(int id, Status status, int discount,
                         const std::vector<OrderLine>& lines, const Catalog& catalog);

private:
    void requireEditable() const;

    int id_;
    Status status_ = Status::New;
    int discount_ = 0;
    std::vector<OrderLine> lines_;
};

std::string makeReceipt(const Order& order, const Catalog& catalog);

} // namespace cafe
