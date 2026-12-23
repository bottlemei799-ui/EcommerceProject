#pragma once
#include <string>
#include <vector>
#include "Backend/Models/Product.h"

struct OrderItem {
    int productId;
    std::string productNameSnapshot;
    int quantity, unitPrice;
    Product* getProduct(std::vector<Product>& catalog) const {
        for (auto& p : catalog) if (p.getProductId() == productId) return &p;
        return nullptr;
    }
    int getQuantity() const { return quantity; }
    int getSubtotal() const { return quantity * unitPrice; }
};
