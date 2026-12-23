#include "Backend/Models/Product.h"

Product::Product(int id, const std::string& title, int dollars, int stock,
                 const std::string& details, const Seller& owner, bool listed)
    : productId(id), price(dollars), stockQuantity(stock), name(title),
      description(details), isListed(listed), seller(owner) {}

std::string Product::category() const { return description.substr(0, description.find('|')); }
std::string Product::author() const
{
    const auto first = description.find('|');
    if (first == std::string::npos) return {};
    const auto end = description.find('|', first + 1);
    return description.substr(first + 1, end - first - 1);
}
std::string Product::summary() const
{
    const auto pos = description.rfind('|');
    return pos == std::string::npos ? description : description.substr(pos + 1);
}
