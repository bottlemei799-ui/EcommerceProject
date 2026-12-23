#pragma once
#include <string>
#include <vector>
#include <sstream>
#include <climits>

namespace accounts
{
    inline bool valid(const std::string& value)
    {
        if (value.empty()) return false;
        for (unsigned char c : value)
            if (c < 32 || c == 127) return false;
        return true;
    }

    enum class Result { Ready, Duplicate, Invalid, Damaged };

    // UTF-8 TSV，每行依序為角色、編號、帳號、雜湊、姓名或店名、信箱、電話、建立時間。
    inline Result append(std::string& data, const std::string& role, int& id,
                         const std::string& username, const std::string& hash,
                         const std::string& name, const std::string& email,
                         const std::string& phone, const std::string& date)
    {
        if (!valid(username) || !valid(hash) || !valid(name) || !valid(email)
            || !valid(phone) || !valid(date)) return Result::Invalid;
        if (!data.empty() && data.back() != '\n') return Result::Damaged;
        std::istringstream rows(data);
        std::string line;
        int highest = 0;
        while (std::getline(rows, line))
        {
            std::istringstream row(line);
            std::string field;
            std::vector<std::string> fields;
            while (std::getline(row, field, '\t'))
            {
                if (!valid(field)) return Result::Damaged;
                fields.push_back(field);
            }
            if (fields.size() != 8 || line.back() == '\t' ||
                (fields[0] != "Buyer" && fields[0] != "Seller")) return Result::Damaged;
            if (fields[0] != role) continue;
            if (fields[2] == username) return Result::Duplicate;
            int number = 0;
            for (char c : fields[1])
            {
                if (c < '0' || c > '9' || number > (INT_MAX - (c - '0')) / 10)
                    return Result::Damaged;
                number = number * 10 + (c - '0');
            }
            if (number < 1 || number == INT_MAX) return Result::Damaged;
            if (number > highest) highest = number;
        }
        id = highest + 1;
        data += role + "\t" + std::to_string(id) + "\t" + username + "\t" + hash
              + "\t" + name + "\t" + email + "\t" + phone + "\t" + date + "\n";
        return Result::Ready;
    }
}
