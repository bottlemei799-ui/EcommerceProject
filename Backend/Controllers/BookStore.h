#pragma once
#include "Backend/Models/Order.h"

namespace bookstore {
    // 讀取同一份目錄及訂單，依角色篩選回傳的訂單。
    bool load(std::vector<Product>& catalog, std::vector<Order>& orders,
              int& nextId, std::string& error, int buyerId, const std::string& storeKey);
    bool writeOrder(const Order& order, bool replacing = false);
    bool saveProduct(const Product& book);
    class WriteLock {
        void* handle = nullptr;
        bool acquired = false;
    public:
        WriteLock();
        ~WriteLock();
        WriteLock(const WriteLock&) = delete;
        WriteLock& operator=(const WriteLock&) = delete;
        explicit operator bool() const { return acquired; }
    };
}
