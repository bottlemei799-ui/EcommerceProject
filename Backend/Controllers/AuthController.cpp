#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "Backend/Controllers/AuthController.h"
#include "Backend/Controllers/AccountStore.h"
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <string>
#pragma comment(lib, "bcrypt.lib")

namespace
{
    std::string hexBytes(const unsigned char* data, size_t length)
    {
        const char alphabet[] = "0123456789abcdef";
        std::string result;
        for (size_t i = 0; i < length; ++i)
        {
            result += alphabet[data[i] >> 4];
            result += alphabet[data[i] & 15];
        }
        return result;
    }

    struct FileHandle
    {
        HANDLE value;
        explicit FileHandle(HANDLE h) : value(h) {}
        FileHandle(const FileHandle&) = delete;
        FileHandle& operator=(const FileHandle&) = delete;
        ~FileHandle() { close(); }
        void close()
        {
            if (value != INVALID_HANDLE_VALUE) CloseHandle(value);
            value = INVALID_HANDLE_VALUE;
        }
    };
}

namespace
{
    bool readAccounts(const std::wstring& path, std::string& data)
    {
    
        FileHandle input(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (input.value == INVALID_HANDLE_VALUE)
        {
            const DWORD reason = GetLastError();
            if (reason != ERROR_FILE_NOT_FOUND && reason != ERROR_PATH_NOT_FOUND) return false;
        }
        else
        {
            LARGE_INTEGER size = {};
            if (!GetFileSizeEx(input.value, &size) || size.QuadPart > 16777216) return false;
            const DWORD bytes = static_cast<DWORD>(size.QuadPart);
            data.resize(bytes);
            DWORD read = 0;
            if (bytes && (!ReadFile(input.value, &data[0], bytes, &read, nullptr) || read != bytes))
                return false;
            input.close();
        }
        return true;
    }

    // 註冊與登入共用相同參數。登入必須取用舊紀錄的鹽值。
    bool derive(std::string& password, unsigned char* salt, unsigned char* output)
    {
        if (password.empty() || password.size() > 65536) return false;
        BCRYPT_ALG_HANDLE alg = nullptr;
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
                                        BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0) return false;
        const bool ok = BCryptDeriveKeyPBKDF2(alg, reinterpret_cast<PUCHAR>(password.data()),
            static_cast<ULONG>(password.size()), salt, 16, 600000, output, 32, 0) >= 0;
        BCryptCloseAlgorithmProvider(alg, 0);
        return ok;
    }

    struct PasswordGuard
    {
        std::string& value;
        ~PasswordGuard() { if (!value.empty()) SecureZeroMemory(value.data(), value.size()); }
    };

    const std::string prefix = "pbkdf2-sha256$600000$";

    bool decode(const std::string& text, unsigned char* bytes, size_t count)
    {
        if (text.size() != 2 * count) return false;
        const std::string digits = "0123456789abcdef";
        for (size_t i = 0; i < count; ++i)
        {
            const auto high = digits.find(text[i * 2]);
            const auto low = digits.find(text[i * 2 + 1]);
            if (high == std::string::npos || low == std::string::npos) return false;
            bytes[i] = static_cast<unsigned char>(high * 16 + low);
        }
        return true;
    }
}

std::string AuthController::makePasswordHash(std::string password)
{
    PasswordGuard guard{password};
    unsigned char salt[16] = {}, key[32] = {};
    if (BCryptGenRandom(nullptr, salt, sizeof salt, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 ||
        !derive(password, salt, key)) return {};
    const auto record = prefix + hexBytes(salt, sizeof salt) + "$" + hexBytes(key, sizeof key);
    SecureZeroMemory(key, sizeof key);
    return record;
}

// 示範身分只存在本次登入期間。負編號與本機註冊的正編號分開。
bool AuthController::loginDemoBuyer(const std::string& provider, const std::string& account)
{
    logout();
    if (provider != "Google" && provider != "Facebook") return false;
    const bool google = provider == "Google";
    currentId = google ? -1 : -2;
    currentRole = "Buyer";
    currentName = account;
    activeBuyer.emplace(google ? "demo_google" : "demo_facebook", "", currentName, "", "");
    activeBuyer->buyerId = currentId;
    return true;
}

void AuthController::logout()
{
    activeBuyer.reset();
    activeSeller.reset();
    currentId = 0;
    currentRole.clear();
    currentName.clear();
    error.clear();
}

bool AuthController::login(const std::string& username, std::string password, const std::string& role)
{
    logout();
    PasswordGuard guard{password};
    const wchar_t* rejected = L"帳號、密碼或登入身分不符，請重新確認。";
    error = rejected;
    if ((role != "Buyer" && role != "Seller") || !accounts::valid(username)
        || password.empty() || password.size() > 65536) return false;

    error = L"無法讀取本機帳號檔，請檢查資料夾權限。";
    wchar_t base[32768] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32768);
    std::string data;
    if (!n || n >= 32768 || !readAccounts(std::wstring(base) + L"\\EcommerceProject\\accounts.tsv", data))
        return false;
    if (data.empty()) { error = L"本機尚無帳號，請先註冊。"; return false; }

    error = L"帳號檔格式異常，請保留原檔以便檢查。";
    if (data.back() != '\n') return false;
    std::istringstream rows(data);
    std::string line, record, name, email, phone, createdAt;
    int sellerRank = 0, slot = 0;
    int id = 0;
    while (std::getline(rows, line))
    {
        std::istringstream row(line);
        std::string fields[8];
        for (auto& field : fields)
            if (!std::getline(row, field, '\t') || !accounts::valid(field)) return false;
        if (!row.eof() || (fields[0] != "Buyer" && fields[0] != "Seller")) return false;
        // accounts.tsv 依註冊順序附加，依賣家註冊順序分配書店。
        if (fields[0]=="Seller") { ++sellerRank; if (fields[2]==username) slot=sellerRank; }
        if (fields[0] != role || fields[2] != username) continue;
        if (id != 0) return false;
        for (char c : fields[1])
        {
            if (c < '0' || c > '9' || id > (INT_MAX - (c - '0')) / 10) return false;
            id = id * 10 + (c - '0');
        }
        if (!id) return false;
        record = fields[3];
        name = fields[4];
        email = fields[5];
        phone = fields[6];
        createdAt = fields[7];
    }
    if (!id) { error = rejected; return false; }
    unsigned char salt[16] = {}, expected[32] = {}, actual[32] = {};
    const auto split = prefix.size() + 32;
    if (record.size() != split + 65 || record.compare(0, prefix.size(), prefix) != 0
        || record[split] != '$' || !decode(record.substr(prefix.size(), 32), salt, 16)
        || !decode(record.substr(split + 1), expected, 32)) return false;
    if (!derive(password, salt, actual))
    {
        error = L"系統無法完成密碼驗證，請稍後再試。";
        return false;
    }
    unsigned int difference = 0;
    for (size_t i = 0; i < sizeof actual; ++i) difference |= actual[i] ^ expected[i];
    SecureZeroMemory(actual, sizeof actual);
    if (difference != 0) { error = rejected; return false; }
    if (role == "Buyer")
    {
        // 畫面不需要密碼雜湊。
        activeBuyer.emplace(username, "", name, email, phone);
        activeBuyer->buyerId = id;
        activeBuyer->createdAt = createdAt;
    }
    else {
        activeSeller.emplace(username,"",name,email,phone);
        activeSeller->sellerId = id;
        activeSeller->createdAt = createdAt;
        if (slot==1) activeSeller->storeKey="demo_books";
        if (slot==2) activeSeller->storeKey="books_2";
    }
    currentId = id;
    currentRole = role;
    currentName = name;
    error.clear();
    return true;
}

bool AuthController::registerBuyer(Buyer buyer)
{
    return save("Buyer", buyer.buyerId, buyer.createdAt, buyer.username,
                buyer.passwordHash, buyer.fullName, buyer.email, buyer.phone);
}

bool AuthController::registerSeller(Seller seller)
{
    return save("Seller", seller.sellerId, seller.createdAt, seller.username,
                seller.passwordHash, seller.storeName, seller.email, seller.phone);
}

bool AuthController::save(const std::string& role, int& id, std::string& createdAt,
    const std::string& username, const std::string& hash, const std::string& name,
    const std::string& email, const std::string& phone)
{
    error = L"無法讀寫本機帳號檔，請檢查資料夾權限與磁碟空間。";
    wchar_t base[32768] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32768);
    if (!n || n >= 32768) return false;
    const std::wstring folder = std::wstring(base) + L"\\EcommerceProject";
    if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;
    const auto path = folder + L"\\accounts.tsv";
    const auto temp = path + L".tmp";
    // 避免兩個程式同時讀到相同的下一個編號。
    FileHandle lock(CreateFileW((path + L".lock").c_str(), GENERIC_WRITE, 0, nullptr,
                                OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr));
    if (lock.value == INVALID_HANDLE_VALUE)
    {
        error = L"無法鎖定帳號檔，請關閉其他執行中的副本並檢查權限。";
        return false;
    }
    std::string data;
    if (!readAccounts(path, data)) return false;
    SYSTEMTIME now = {};
    GetLocalTime(&now);
    char date[32] = {};
    std::snprintf(date, sizeof date, "%04d-%02d-%02d %02d:%02d:%02d",
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    createdAt = date;
    switch (accounts::append(data, role, id, username, hash, name, email, phone, createdAt))
    {
    case accounts::Result::Duplicate:
        error = L"這個身分已使用此帳號，請更換帳號。"; return false;
    case accounts::Result::Invalid:
        error = L"欄位不可空白或含有定位字元與換行。"; return false;
    case accounts::Result::Damaged:
        error = L"帳號檔格式異常，已停止寫入。請保留原檔以便檢查。"; return false;
    case accounts::Result::Ready: break;
    }
    if (data.size() > 16777216) { error = L"帳號檔超過示範版的 16 MB 上限。"; return false; }
    FileHandle out(CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr));
    if (out.value == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(out.value, data.data(), static_cast<DWORD>(data.size()),
                               &written, nullptr) && written == data.size() && FlushFileBuffers(out.value);
    out.close();
    if (!ok || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileW(temp.c_str());
        return false;
    }
    error.clear();
    return true;
}
