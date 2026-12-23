#pragma once
#include <string>
class AuthController;

class Seller
{
    friend class AuthController;
private:
    std::string storeKey;
    int sellerId = 0;
    std::string username, passwordHash, storeName, email, phone, createdAt;

public:
    const std::string& catalogKey() const { return storeKey; }
    const std::string& getStoreName() const { return storeName; }
    const std::string& getUsername() const { return username; }
    // 字串使用 UTF-8。密碼欄位只接受已產生的雜湊紀錄。
    Seller(const std::string& account, const std::string& hash,
          const std::string& name, const std::string& mail, const std::string& tel);
};
