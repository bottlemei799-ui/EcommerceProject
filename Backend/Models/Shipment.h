#pragma once
#include <string>
#include <ctime>

class Order;
class Shipment {
public:
    int shipmentId;
    std::string trackingNumber;
    std::string status = "Pending";
    long long createdAt = std::time(nullptr);
    long long shippedAt = 0;
    explicit Shipment(const Order& order);
    void setTrackingNumber(const std::string& number) { trackingNumber = number; }
    void markShipped() { status = "Shipped"; shippedAt = std::time(nullptr); }
};
