#pragma once

#include "model.hpp"
#include <filesystem>

namespace cafe {

class OrderStore {
public:
    explicit OrderStore(std::filesystem::path file);
    std::vector<Order> load(const Catalog& catalog) const;
    void save(const std::vector<Order>& orders) const;

private:
    std::filesystem::path file_;
};

std::filesystem::path exportReceipt(const Order& order, const Catalog& catalog);

} // namespace cafe
