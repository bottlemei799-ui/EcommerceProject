#include "Backend/Models/Order.h"

Shipment::Shipment(const Order& order) : shipmentId(order.getOrderId()) {}

std::string Order::ship()
{
    if (getStatus() != "Paid" || shipment || !payment || payment->status != "Success")
        return "NotAllowed";
    shipment.emplace(*this);
    shipment->setTrackingNumber("SHIP-" + std::to_string(getOrderId()));
    shipment->markShipped();
    markShipped();
    return "Success";
}
