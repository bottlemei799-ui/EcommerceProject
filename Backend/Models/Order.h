#pragma once
#include "Backend/Models/OrderItem.h"
#include <vector>
#include <ctime>
#include "Backend/Models/Shipment.h"
#include <optional>
#include "Backend/Models/Payment.h"

class Order {
    std::vector<OrderItem> items;
    int totalAmount = 0;
    std::string status = "PendingPayment";
public:
    std::optional<PaymentRecord> payment;
    std::optional<Shipment> shipment;
    std::string ship();
    void markShipped() { status = "Shipped"; }
    void markPaid() { status = "Paid"; }
    void cancel() { status = "Cancelled"; }
    int orderId, buyerId;
    std::string seller;
    long long createdAt;
    Order(int id, int buyer, const std::string& store, long long time = std::time(nullptr))
        : orderId(id), buyerId(buyer), seller(store), createdAt(time) {}
    void addItem(const OrderItem& item) { items.push_back(item); }
    int calculateTotal() {
        totalAmount = 0;
        for (const auto& item : items) totalAmount += item.getSubtotal();
        return totalAmount;
    }
    int getOrderId() const { return orderId; }
    int getTotal() const { return totalAmount; }
    const std::string& getStatus() const { return status; }
    const std::vector<OrderItem>& getItems() const { return items; }
};
