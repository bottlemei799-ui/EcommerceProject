#pragma once
#include "Backend/Models/Cart.h"
#include <optional>
#include <vector>
#include <string>
#include "Backend/Models/Buyer.h"
#include "Backend/Models/Product.h"

class BuyerController
{
    std::optional<Buyer> currentBuyer;
    std::vector<Product> catalog;
    Cart cart;
    std::vector<Order> orders;
    int nextId = 1001;
    std::string error;
    bool loadOrders();
    Product* findBook(int id);
public:
    explicit BuyerController(const std::optional<Buyer>& buyer);
    bool addToCart(int productId, int quantity);
    bool updateCartItem(int productId, int quantity);
    void removeCartItem(int productId) { cart.removeItem(productId); }
    const Cart& getCart() const { return cart; }
    const Order* checkout();
    std::string pay(int orderId, bool simulatedSuccess);
    const std::vector<Order>& viewOrders() const { return orders; }
    const std::string& lastError() const { return error; }
    bool isDemo() const { return currentBuyer && currentBuyer->getBuyerId() < 0; }
    bool isGuest() const { return !currentBuyer.has_value(); }
    std::vector<Product> searchProducts(const std::string& keyword) const;
};
