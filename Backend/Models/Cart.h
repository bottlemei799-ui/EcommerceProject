#pragma once
#include "Backend/Models/CartItem.h"
#include "Backend/Models/Order.h"
#include <optional>
#include <set>

class Cart {
    std::vector<CartItem> items;
public:
    const std::vector<CartItem>& getItems() const { return items; }
    bool addItem(const Product& product, int quantity);
    bool updateItemQuantity(int productId, int quantity);
    void removeItem(int productId);
    // 依商品編號分成結帳批次與保留批次，保留原始單價及數量。
    Cart subset(const std::set<int>& ids, bool included) const {
        Cart result;
        for (const auto& line : items)
            if (ids.contains(line.getProduct().getProductId()) == included)
                result.items.push_back(line);
        return result;
    }
    void clear() { items.clear(); }
    int calculateTotal() const;
    int count() const;
    std::optional<Order> checkout(std::vector<Product>& catalog, int id, int buyerId,
                                  std::string& error) const;
};
