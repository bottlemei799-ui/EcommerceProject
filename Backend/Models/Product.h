#pragma once
#include <string>
#include "Backend/Models/Seller.h"

class Product
{
    int productId, price, stockQuantity, reservedQuantity = 0;
    int soldQuantity = 0;
    std::string name, description;
    bool isListed;
    Seller seller;
public:
    // 示範書目皆以整數新台幣計價。description 格式為「分類|作者|簡介」。
    Product(int id, const std::string& title, int dollars, int stock,
            const std::string& details, const Seller& owner, bool listed = true);
    int getProductId() const { return productId; }
    const std::string& getName() const { return name; }
    const std::string& getDescription() const { return description; }
    int getPrice() const { return price; }
    int getAvailableStock() const { return stockQuantity - reservedQuantity; }
    const Seller& getSeller() const { return seller; }
    bool checkStock(int quantity) const { return isListed && quantity > 0 && quantity <= getAvailableStock(); }
    bool reserveStock(int quantity) {
        if (!checkStock(quantity)) return false;
        reservedQuantity += quantity;
        return true;
    }
    int getReservedQuantity() const { return reservedQuantity; }
    bool deductReservedStock(int quantity) {
        if (quantity <= 0 || quantity > reservedQuantity || quantity > stockQuantity) return false;
        soldQuantity += quantity;
        stockQuantity -= quantity;
        reservedQuantity -= quantity;
        return true;
    }
    void releaseReservedStock(int quantity) {
        if (quantity > 0 && quantity <= reservedQuantity) reservedQuantity -= quantity;
    }
    int sold() const { return soldQuantity; }
    int stock() const { return stockQuantity; }
    void updateStock(int quantity) {
        if (quantity >= reservedQuantity) stockQuantity = quantity;
    }
    void list() { isListed = true; }
    void unlist() { isListed = false; }
    bool listed() const { return isListed; }
    std::string category() const;
    std::string author() const;
    std::string summary() const;
};
