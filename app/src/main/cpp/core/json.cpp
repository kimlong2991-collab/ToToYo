#include "core/json.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace totoyo {

struct Json::Reader {
    std::string_view s;
    std::size_t at = 0;

    void space() {
        while (at < s.size() && (s[at] == ' ' || s[at] == '\n' || s[at] == '\r' || s[at] == '\t')) {
            ++at;
        }
    }
    bool take(std::string_view word) {
        if (s.substr(at, word.size()) != word) {
            return false;
        }
        at += word.size();
        return true;
    }
    static void add(std::string* out, uint32_t c) {
        if (c < 0x80) {
            *out += static_cast<char>(c);
        } else if (c < 0x800) {
            *out += static_cast<char>(0xC0 | (c >> 6));
            *out += static_cast<char>(0x80 | (c & 63));
        } else {
            *out += static_cast<char>(0xE0 | (c >> 12));
            *out += static_cast<char>(0x80 | ((c >> 6) & 63));
            *out += static_cast<char>(0x80 | (c & 63));
        }
    }
    bool string(std::string* out) {
        if (!take("\"")) {
            return false;
        }
        while (at < s.size()) {
            const char c = s[at++];
            if (c == '"') {
                return true;
            }
            if (c != '\\') {
                *out += c;
                continue;
            }
            if (at >= s.size()) {
                return false;
            }
            switch (s[at++]) {
                case 'n': *out += '\n'; break;
                case 't': *out += '\t'; break;
                case 'r': *out += '\r'; break;
                case 'b':
                case 'f': break;
                case 'u': {
                    const std::string part(s.substr(at, 4));
                    char* end = nullptr;
                    const unsigned long code = std::strtoul(part.c_str(), &end, 16);
                    if (part.size() != 4 || end != part.c_str() + 4) {
                        return false;
                    }
                    at += 4;
                    add(out, static_cast<uint32_t>(code));
                    break;
                }
                default: *out += s[at - 1]; break;
            }
        }
        return false;
    }
    bool value(Json* out, int depth) {
        space();
        if (depth > 16 || at >= s.size()) {
            return false;
        }
        if (s[at] == '"') {
            out->kind_ = Kind::kText;
            return string(&out->text_);
        }
        if (take("{")) {
            out->kind_ = Kind::kObject;
            space();
            if (take("}")) {
                return true;
            }
            do {
                space();
                std::string key;
                if (!string(&key)) {
                    return false;
                }
                space();
                if (!take(":") || !value(&out->fields_[key], depth + 1)) {
                    return false;
                }
                space();
            } while (take(","));
            return take("}");
        }
        if (take("[")) {
            out->kind_ = Kind::kList;
            space();
            if (take("]")) {
                return true;
            }
            do {
                out->list_.emplace_back();
                if (!value(&out->list_.back(), depth + 1)) {
                    return false;
                }
                space();
            } while (take(","));
            return take("]");
        }
        if (take("true")) {
            out->kind_ = Kind::kYes;
            return true;
        }
        if (take("false")) {
            out->kind_ = Kind::kNo;
            return true;
        }
        if (take("null")) {
            return true;
        }
        const std::size_t from = at;
        while (at < s.size() && (s[at] == '-' || s[at] == '+' || s[at] == '.' || s[at] == 'e' || s[at] == 'E' || (s[at] >= '0' && s[at] <= '9'))) {
            ++at;
        }
        const std::string part(s.substr(from, at - from));
        char* end = nullptr;
        out->number_ = std::strtod(part.c_str(), &end);
        out->kind_ = Kind::kNumber;
        return !part.empty() && *end == '\0' && std::isfinite(out->number_);
    }
};

Json Json::parse(std::string_view text) {
    Json out;
    Reader reader{text};
    if (!reader.value(&out, 0)) {
        return {};
    }
    reader.space();
    return reader.at == text.size() ? out : Json();
}

const Json& Json::operator[](std::string_view key) const {
    static const Json nothing;
    const auto found = fields_.find(key);
    return found == fields_.end() ? nothing : found->second;
}

int Json::number() const { return static_cast<int>(std::clamp(number_, -2e9, 2e9)); }
int64_t Json::large() const { return static_cast<int64_t>(std::clamp(number_, -9e15, 9e15)); }

Json& Json::set(const std::string& key, std::string_view value) {
    Json& j = fields_[key];
    j = {};
    j.kind_ = Kind::kText;
    j.text_ = value;
    return *this;
}
Json& Json::set(const std::string& key, int value) {
    Json& j = fields_[key];
    j = {};
    j.kind_ = Kind::kNumber;
    j.number_ = value;
    return *this;
}
Json& Json::set(const std::string& key, bool value) {
    Json& j = fields_[key];
    j = {};
    j.kind_ = value ? Kind::kYes : Kind::kNo;
    return *this;
}

std::string Json::write() const {
    const auto quoted = [](const std::string& text) {
        std::string out = "\"";
        for (const char c : text) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else if (static_cast<unsigned char>(c) < 0x20) {
                char code[8];
                std::snprintf(code, sizeof(code), "\\u%04x", static_cast<unsigned>(c));
                out += code;
            } else {
                out += c;
            }
        }
        return out + "\"";
    };
    switch (kind_) {
        case Kind::kNothing: return "null";
        case Kind::kNo: return "false";
        case Kind::kYes: return "true";
        case Kind::kNumber: return std::to_string(large());
        case Kind::kText: return quoted(text_);
        case Kind::kList: {
            std::string out = "[";
            for (const Json& j : list_) {
                out += (out.size() > 1 ? "," : "") + j.write();
            }
            return out + "]";
        }
        case Kind::kObject: break;
    }
    std::string out = "{";
    for (const auto& [key, j] : fields_) {
        out += (out.size() > 1 ? "," : "") + quoted(key) + ":" + j.write();
    }
    return out + "}";
}

}  // namespace totoyo
