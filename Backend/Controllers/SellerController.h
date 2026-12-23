#pragma once
#include "Backend/Models/Order.h"

class SellerController {
    Seller currentSeller;
    std::vector<Product> books;
    std::vector<Order> orders;
    std::string error;
    enum class Change { Stock, List, Unlist };
    bool change(int id, Change action, int quantity);
public:
    explicit SellerController(const Seller& seller) : currentSeller(seller) { refresh(); }
    bool refresh();
    const std::vector<Product>& viewProducts() const { return books; }
    const std::vector<Order>& viewOrders() const { return orders; }
    bool updateStock(int productId,int quantity) { return change(productId,Change::Stock,quantity); }
    bool listProduct(int productId) { return change(productId,Change::List,0); }
    bool unlistProduct(int productId) { return change(productId,Change::Unlist,0); }
    std::string shipOrder(int orderId);
    const std::string& lastError() const { return error; }
};
