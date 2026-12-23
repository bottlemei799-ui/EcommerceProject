#include "Backend/Models/Buyer.h"

Buyer::Buyer(const std::string& account, const std::string& hash,
             const std::string& name, const std::string& mail, const std::string& tel)
    : username(account), passwordHash(hash), fullName(name), email(mail), phone(tel)
{
}
