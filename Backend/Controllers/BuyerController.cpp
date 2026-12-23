#include "Backend/Controllers/BookStore.h"
#include <utility>
#include "Backend/Controllers/BuyerController.h"

namespace
{
    std::string fold(std::string s)
    {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        return s;
    }
}

BuyerController::BuyerController(const std::optional<Buyer>& buyer) : currentBuyer(buyer)
{
    loadOrders();
}

std::vector<Product> BuyerController::searchProducts(const std::string& keyword) const
{
    std::vector<Product> result;
    const auto query = fold(keyword);
    for (const auto& book : catalog)
    {
        if (!book.listed()) continue;
        if (query.empty() || fold(book.getName()).find(query) != std::string::npos ||
            fold(book.getSeller().getStoreName()).find(query) != std::string::npos ||
            fold(book.getDescription()).find(query) != std::string::npos)
            result.push_back(book);
    }
    return result;
}

Product* BuyerController::findBook(int id)
{
    for (auto& p : catalog) if (p.getProductId() == id) return &p;
    return nullptr;
}

bool BuyerController::addToCart(int id, int quantity)
{
    const auto* p = findBook(id);
    return currentBuyer && p && cart.addItem(*p,quantity);
}

bool BuyerController::updateCartItem(int id, int quantity)
{
    const auto* p = findBook(id);
    return currentBuyer && p && p->checkStock(quantity) && cart.updateItemQuantity(id,quantity);
}

bool BuyerController::loadOrders()
{
    return bookstore::load(catalog,orders,nextId,error,currentBuyer ? currentBuyer->getBuyerId() : 0,{});
}

const Order* BuyerController::checkout()
{
    if (isGuest()) { error="請先登入買家帳號。"; return nullptr; }
    try {
        bookstore::WriteLock lock;
        if (!lock) {
            error="其他視窗正在結帳，請稍後重試。"; return nullptr;
        }

        // 本機帳號重新載入已保留數量。示範買家的訂單只存在本次登入。
        BuyerController fresh(currentBuyer);
        if (!fresh.error.empty()) { error=fresh.error; return nullptr; }
        if (!isDemo()) {
            catalog.swap(fresh.catalog);
            orders.swap(fresh.orders);
            nextId=fresh.nextId;
        }
        auto staged=catalog;
        const auto batch = cart.subset(checkoutIds,true);
        if (checkoutIds.empty() || batch.getItems().size() != checkoutIds.size()) {
            error="請重新勾選要結帳的書籍。";
            return nullptr;
        }
        auto remaining = cart.subset(checkoutIds,false);
        auto order=batch.checkout(staged,nextId,currentBuyer->getBuyerId(),error);
        if (!order) return nullptr;
        auto updated=orders;
        updated.push_back(*order);
        if (!isDemo() && !bookstore::writeOrder(*order)) {
            error="訂單無法寫入，購物車已保留。"; return nullptr;
        }
        orders.swap(updated);
        catalog.swap(staged);
        ++nextId;
        cart = std::move(remaining);
        checkoutIds.clear();
        error.clear();
        return &orders.back();
    } catch (const std::exception&) {
        error="結帳失敗，請確認本機資料夾可寫入。購物車已保留。";
        return nullptr;
    }
}

std::string BuyerController::pay(int orderId, bool simulatedSuccess)
{
    error.clear();
    if (isGuest()) return "NotAllowed";
    try {
        bookstore::WriteLock lock;
        if (!lock) {
            error="其他視窗正在處理訂單，請稍後重試。"; return "Error";
        }


        if (!isDemo()) {
            BuyerController fresh(currentBuyer);
            if (!fresh.error.empty()) { error = fresh.error; return "Error"; }
            orders.swap(fresh.orders);
            catalog.swap(fresh.catalog);
            nextId = fresh.nextId;
        }
        auto updated = orders;
        for (auto& order : updated) {
            if (order.orderId != orderId || order.buyerId != currentBuyer->getBuyerId()) continue;
            auto staged = catalog;
            Payment payment(order, staged);
            auto result = payment.initiatePayment(simulatedSuccess);
            if (result == "NotAllowed") return result;
            if (result == "Error") {
                error = "庫存保留紀錄異常，未變更訂單。";
                return result;
            }
            if (!isDemo() && !bookstore::writeOrder(order,true)) {
                error = "無法儲存付款結果，請檢查訂單資料夾權限。";
                return "Error";
            }
            orders.swap(updated);
            catalog.swap(staged);
            return result;
        }
        return "NotAllowed";
    } catch (const std::exception&) {
        error = "無法更新訂單，請確認本機檔案可讀寫。";
        return "Error";
    }
}
