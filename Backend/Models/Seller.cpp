#include "Backend/Models/Seller.h"

Seller::Seller(const std::string& account, const std::string& hash,
             const std::string& name, const std::string& mail, const std::string& tel)
    : username(account), passwordHash(hash), storeName(name), email(mail), phone(tel)
{
}
