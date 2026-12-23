#include "Backend/Controllers/SellerController.h"
#include "Backend/Controllers/BookStore.h"
#include <exception>

bool SellerController::refresh()
{
    books.clear();
    orders.clear();
    error.clear();
    if (currentSeller.catalogKey().empty()) return true;
    int nextId = 0;
    if (!bookstore::load(books,orders,nextId,error,0,currentSeller.catalogKey())) {
        books.clear();
        return false;
    }
    return true;
}

bool SellerController::change(int id, Change action, int quantity)
{
    bookstore::WriteLock lock;
    if (!lock) { error="其他視窗正在更新，請稍後再試。"; return false; }
    if (!refresh()) return false;
    for (auto& book : books) {
        if (book.getProductId()!=id || book.getSeller().getUsername()!=currentSeller.catalogKey()) continue;
        Product updated = book;
        if (action==Change::Stock) {
            if (quantity<book.getReservedQuantity() || quantity>100) {
                error="庫存不可低於已保留數量，且每種書籍最多 100 本。";
                return false;
            }
            updated.updateStock(quantity);
        } else if (action==Change::List) updated.list();
        else updated.unlist();
        try {
            if (bookstore::saveProduct(updated)) {
                book=updated;
                return true;
            }
        } catch (const std::exception&) {}
        error="未能儲存書籍異動，請檢查 Inventory 資料夾。";
        return false;
    }
    error="找不到您管理的書籍。";
    return false;
}

std::string SellerController::shipOrder(int orderId)
{
    bookstore::WriteLock lock;
    if (!lock) { error="其他視窗正在更新，請稍後再試。"; return "Error"; }
    if (!refresh()) return "Error";
    for (auto& order : orders) {
        if (order.orderId!=orderId || order.seller!=currentSeller.catalogKey()) continue;
        Order updated=order;
        const auto result=updated.ship();
        if (result!="Success") return result;
        try {
            if (bookstore::writeOrder(updated,true)) {
                order=updated;
                return result;
            }
        } catch (const std::exception&) {}
        error="無法儲存出貨紀錄，請檢查 Orders 資料夾。";
        return "Error";
    }
    return "NotAllowed";
}
