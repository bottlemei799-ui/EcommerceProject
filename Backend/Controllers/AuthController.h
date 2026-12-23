#pragma once
#include <string>
#include <optional>
#include "Backend/Models/Buyer.h"
#include "Backend/Models/Seller.h"

class AuthController
{
public:
    bool login(const std::string& username, std::string password, const std::string& role);
    bool loginDemoBuyer(const std::string& provider, const std::string& account);
    void logout();
    const std::string& displayName() const { return currentName; }
    const std::string& roleName() const { return currentRole; }
    const std::optional<Buyer>& buyerSession() const { return activeBuyer; }
    const std::optional<Seller>& sellerSession() const { return activeSeller; }
    int userId() const { return currentId; }

    bool registerBuyer(Buyer buyer);
    bool registerSeller(Seller seller);
    static std::string makePasswordHash(std::string password);
    const std::wstring& lastError() const { return error; }

private:
    std::optional<Buyer> activeBuyer;
    std::optional<Seller> activeSeller;
    int currentId = 0;
    std::string currentName, currentRole;
    std::wstring error;
    bool save(const std::string& role, int& id, std::string& createdAt,
              const std::string& username, const std::string& hash,
              const std::string& name, const std::string& email, const std::string& phone);
};
