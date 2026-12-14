#include "discount.hpp"

#include <algorithm>
#include <cctype>

namespace cafe {
namespace {

std::string normalize(std::string value) {
    value.erase(std::remove_if(value.begin(), value.end(), [](unsigned char c) {
        return std::isspace(c) != 0;
    }), value.end());
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

} // namespace

std::unique_ptr<DiscountPolicy> PromoCatalog::fromCode(std::string code) const {
    const auto normalized = normalize(std::move(code));
    if (normalized.empty()) {
        return std::make_unique<NoDiscount>();
    }
    if (normalized == "HAE10") {
        return std::make_unique<PromoCodeDiscount>("HAE10", 10);
    }
    if (normalized == "CAFE20") {
        return std::make_unique<PromoCodeDiscount>("CAFE20", 20);
    }
    if (normalized == "STUDENT15") {
        return std::make_unique<PromoCodeDiscount>("STUDENT15", 15);
    }
    if (normalized == "SWEET5") {
        return std::make_unique<PromoCodeDiscount>("SWEET5", 5);
    }
    throw std::runtime_error("Промокод не найден.");
}

} // namespace cafe
