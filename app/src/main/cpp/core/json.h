#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace totoyo {

// A message of the server. Everything that is missing or has another kind reads as empty, 0 or false.
class Json {
public:
    // An empty value if the text is damaged.
    static Json parse(std::string_view text);
    static Json object() {
        Json j;
        j.kind_ = Kind::kObject;
        return j;
    }

    const Json& operator[](std::string_view key) const;
    bool has(std::string_view key) const { return (*this)[key].kind_ != Kind::kNothing; }
    const std::vector<Json>& list() const { return list_; }
    const std::map<std::string, Json, std::less<>>& fields() const { return fields_; }
    const std::string& text() const { return text_; }
    double real() const { return number_; }
    int number() const;
    int64_t large() const;
    bool yes() const { return kind_ == Kind::kYes; }
    bool empty() const { return kind_ == Kind::kNothing; }

    Json& set(const std::string& key, std::string_view value);
    Json& set(const std::string& key, const char* value) { return set(key, std::string_view(value)); }
    Json& set(const std::string& key, int value);
    Json& set(const std::string& key, bool value);
    std::string write() const;

private:
    enum class Kind { kNothing, kNo, kYes, kNumber, kText, kList, kObject };
    struct Reader;

    Kind kind_ = Kind::kNothing;
    double number_ = 0.0;
    std::string text_;
    std::vector<Json> list_;
    std::map<std::string, Json, std::less<>> fields_;
};

}  // namespace totoyo
