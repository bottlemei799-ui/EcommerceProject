#pragma once
#include <string>
#include "Backend/Models/Product.h"

struct OrderItem {
    int productId;
    std::string productNameSnapshot;
    int quantity, unitPrice;
    int getQuantity() const { return quantity; }
    int getSubtotal() const { return quantity * unitPrice; }
};
