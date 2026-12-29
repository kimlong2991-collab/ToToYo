#pragma once

#include <algorithm>
#include <cstdio>
#include <string>

namespace totoyo {

// 1234 becomes 1,234.
inline std::string withCommas(int number) {
    std::string text = std::to_string(number < 0 ? -static_cast<long long>(number) : static_cast<long long>(number));
    for (int i = static_cast<int>(text.size()) - 3; i > 0; i -= 3) {
        text.insert(static_cast<std::size_t>(i), ",");
    }
    return number < 0 ? "-" + text : text;
}

// Never longer than 7 signs: 99,999 then 123.4K then 1.23M. Always rounded down, so that nobody sees more than
// there is.
inline std::string moneyText(int number) {
    if (number < 100000) {
        return withCommas(std::max(number, 0));
    }
    char text[24];
    if (number < 1000000) {
        std::snprintf(text, sizeof(text), "%d.%dK", number / 1000, number / 100 % 10);
    } else {
        std::snprintf(text, sizeof(text), "%d.%02dM", number / 1000000, number / 10000 % 100);
    }
    return text;
}

}  // namespace totoyo
