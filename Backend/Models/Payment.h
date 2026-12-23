#pragma once
#include "Backend/Models/Product.h"
#include <vector>
#include <string>

class Order;

// 訂單只保存交易資料，不保存指向本次操作的參考。
struct PaymentRecord {
    int paymentId;
    int amount;
    std::string paymentMethod = "Simulation";
    std::string transactionId;
    std::string status = "Pending";
    long long paidAt = 0;
};

class Payment : public PaymentRecord {
    Order& order;
    std::vector<Product>& catalog;
public:
    Payment(Order& target, std::vector<Product>& products);
    std::string initiatePayment(bool simulatedSuccess);
    void markSuccess(const std::string& id);
    void markFailed();
};
