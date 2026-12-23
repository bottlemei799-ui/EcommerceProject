#pragma once
#include <string>
class AuthController;

class Buyer
{
    friend class AuthController;
private:
    int buyerId = 0;
    std::string username, passwordHash, fullName, email, phone, createdAt;

public:
    int getBuyerId() const { return buyerId; }
    const std::string& getFullName() const { return fullName; }
    // 字串使用 UTF-8。密碼欄位只接受已產生的雜湊紀錄。
    Buyer(const std::string& account, const std::string& hash,
          const std::string& name, const std::string& mail, const std::string& tel);
};
