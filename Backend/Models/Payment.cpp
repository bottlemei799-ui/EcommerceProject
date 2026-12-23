#include "Backend/Models/Order.h"
#include <ctime>

Payment::Payment(Order& target, std::vector<Product>& products)
    : PaymentRecord{target.getOrderId(), target.getTotal(), "Simulation", "", "Pending", 0},
      order(target), catalog(products) {}

void Payment::markSuccess(const std::string& id)
{
    transactionId = id;
    paidAt = std::time(nullptr);
    status = "Success";
}

void Payment::markFailed()
{
    status = "Failed";
}

std::string Payment::initiatePayment(bool simulatedSuccess)
{
    if (order.getStatus() != "PendingPayment" || order.payment || amount <= 0)
        return "NotAllowed";
    // 在副本上操作，任一品項異常都不會留下部分扣庫存的結果。
    auto staged = catalog;
    for (const auto& item : order.getItems()) {
        auto* book = item.getProduct(staged);
        const int qty = item.getQuantity();
        if (!book || qty <= 0 || qty > book->getReservedQuantity()) return "Error";
        if (simulatedSuccess) {
            if (!book->deductReservedStock(qty)) return "Error";
        } else {
            book->releaseReservedStock(qty);
        }
    }
    if (simulatedSuccess) {
        markSuccess("SIM-" + std::to_string(paymentId));
        order.markPaid();
    } else {
        markFailed();
        order.cancel();
    }
    order.payment = static_cast<const PaymentRecord&>(*this);
    catalog.swap(staged);
    return status;
}
