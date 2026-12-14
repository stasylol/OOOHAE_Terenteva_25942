#pragma once

#include "model.hpp"
#include <memory>
#include <string>
#include <string_view>

namespace cafe {

// Полиморфная стратегия скидки: общий интерфейс + разные реализации.
class DiscountPolicy {
public:
    virtual ~DiscountPolicy() = default;
    virtual std::string name() const = 0;
    virtual Money apply(Money subtotal) const = 0;
    virtual int percent() const = 0;
};

class NoDiscount final : public DiscountPolicy {
public:
    std::string name() const override { return "Без скидки"; }
    Money apply(Money) const override { return 0; }
    int percent() const override { return 0; }
};

class PercentDiscount final : public DiscountPolicy {
public:
    explicit PercentDiscount(int percent) : percent_(percent) {
        if (percent_ < 0 || percent_ > 100) {
            throw std::runtime_error("Скидка должна быть от 0 до 100 процентов.");
        }
    }
    std::string name() const override { return "Скидка " + std::to_string(percent_) + "%"; }
    Money apply(Money subtotal) const override { return (subtotal * percent_ + 50) / 100; }
    int percent() const override { return percent_; }

private:
    int percent_ = 0;
};

class PromoCodeDiscount final : public DiscountPolicy {
public:
    PromoCodeDiscount(std::string code, int percent)
        : code_(std::move(code)), percent_(percent) {
        if (percent_ < 0 || percent_ > 100) {
            throw std::runtime_error("Скидка должна быть от 0 до 100 процентов.");
        }
    }
    std::string name() const override { return "Промокод " + code_ + " (-" + std::to_string(percent_) + "%)"; }
    Money apply(Money subtotal) const override { return (subtotal * percent_ + 50) / 100; }
    int percent() const override { return percent_; }
    const std::string& code() const { return code_; }

private:
    std::string code_;
    int percent_ = 0;
};

// Фабрика: инкапсулирует правила выбора скидки по промокоду.
class PromoCatalog {
public:
    std::unique_ptr<DiscountPolicy> fromCode(std::string code) const;
};

} // namespace cafe
