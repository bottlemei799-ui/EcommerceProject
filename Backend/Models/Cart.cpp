#include "Backend/Models/Cart.h"
#include <algorithm>

bool Cart::addItem(const Product& p, int n)
{
    if (!p.checkStock(n)) return false;
    for (auto& item : items) {
        if (item.getProduct().getProductId() != p.getProductId()) continue;
        if (item.getQuantity() > p.getAvailableStock() - n) return false;
        item.updateQuantity(item.getQuantity() + n);
        return true;
    }
    items.emplace_back(p, n);
    return true;
}

bool Cart::updateItemQuantity(int id, int n)
{
    for (auto& item : items) {
        if (item.getProduct().getProductId() != id || !item.getProduct().checkStock(n)) continue;
        item.updateQuantity(n);
        return true;
    }
    return false;
}

void Cart::removeItem(int id)
{
    std::erase_if(items, [id](const CartItem& item){ return item.getProduct().getProductId() == id; });
}

int Cart::calculateTotal() const
{
    int sum = 0;
    for (const auto& item : items) sum += item.getSubtotal();
    return sum;
}

int Cart::count() const
{
    int sum = 0;
    for (const auto& item : items) sum += item.getQuantity();
    return sum;
}

// 在暫存的商品清單保留庫存。訂單存檔成功後控制器才取代原始清單並清空購物車。
std::optional<Order> Cart::checkout(std::vector<Product>& catalog, int id, int buyerId,
                                   std::string& error) const
{
    if (items.empty()) { error = "購物車是空的。"; return {}; }
    std::vector<Product*> books;
    for (const auto& item : items) {
        const int pid = item.getProduct().getProductId();
        auto it = std::find_if(catalog.begin(),catalog.end(),[pid](const Product& p){
            return p.getProductId() == pid;
        });
        if (it == catalog.end() || !it->checkStock(item.getQuantity())) {
            error = item.getProduct().getName() + " 已下架或可用庫存不足。";
            return {};
        }
        if (!books.empty() && books.front()->getSeller().getUsername() != it->getSeller().getUsername()) {
            error = "一次只能結帳同一賣家的書籍。"; return {};
        }
        books.push_back(&*it);
    }
    for (size_t i=0; i<books.size(); ++i) {
        if (!books[i]->reserveStock(items[i].getQuantity())) {
            for (size_t j=0; j<i; ++j) books[j]->releaseReservedStock(items[j].getQuantity());
            error = "保留失敗，已釋放本次保留的庫存。";
            return {};
        }
    }
    Order order(id,buyerId,books.front()->getSeller().getUsername());
    for (size_t i=0; i<books.size(); ++i)
        order.addItem({books[i]->getProductId(), books[i]->getName(),
                       items[i].getQuantity(), items[i].getUnitPrice()});
    order.calculateTotal();
    return order;
}
