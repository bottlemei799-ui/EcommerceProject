#pragma once
#include "Backend/Models/CartItem.h"
#include "Backend/Models/Order.h"
#include <optional>

class Cart {
    std::vector<CartItem> items;
public:
    const std::vector<CartItem>& getItems() const { return items; }
    bool addItem(const Product& product, int quantity);
    bool updateItemQuantity(int productId, int quantity);
    void removeItem(int productId);
    void clear() { items.clear(); }
    int calculateTotal() const;
    int count() const;
    std::optional<Order> checkout(std::vector<Product>& catalog, int id, int buyerId,
                                  std::string& error) const;
};
