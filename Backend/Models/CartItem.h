#pragma once
#include "Backend/Models/Product.h"

class CartItem {
    Product product;
    int quantity;
    int unitPrice;
public:
    CartItem(const Product& p, int n): product(p), quantity(n), unitPrice(p.getPrice()) {}
    const Product& getProduct() const { return product; }
    int getQuantity() const { return quantity; }
    void updateQuantity(int n) { if (n > 0) quantity = n; }
    int getUnitPrice() const { return unitPrice; }
    int getSubtotal() const { return quantity * unitPrice; }
};
