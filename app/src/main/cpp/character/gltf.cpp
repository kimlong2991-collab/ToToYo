#include "character/gltf.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>

namespace totoyo::character {
namespace {

// ---------------------------------------------------------------- JSON

struct Json {
    enum class Type { kNull, kBool, kNumber, kText, kList, kObject };
    Type type = Type::kNull;
    double number = 0.0;
    std::string text;
    std::vector<Json> list;
    std::map<std::string, Json, std::less<>> object;

    const Json& operator[](std::string_view key) const {
        static const Json kNone;
        const auto it = object.find(key);
        return it == object.end() ? kNone : it->second;
    }
    const Json& operator[](std::size_t i) const {
        static const Json kNone;
        return i < list.size() ? list[i] : kNone;
    }
    bool has(std::string_view key) const { return object.find(key) != object.end(); }
    int integer(int otherwise) const { return type == Type::kNumber && std::fabs(number) < 2.0e9 ? static_cast<int>(number) : otherwise; }
    float real(float otherwise) const { return type == Type::kNumber ? static_cast<float>(number) : otherwise; }
};

class JsonReader {
public:
    explicit JsonReader(std::string_view text) : at_(text.data()), end_(text.data() + text.size()) {}

    bool read(Json* out, int depth = 0) {
        skip();
        if (at_ == end_ || depth > 60) {
            return false;
        }
        switch (*at_) {
            case '{': return readObject(out, depth);
            case '[': return readList(out, depth);
            case '"': out->type = Json::Type::kText; return readText(&out->text);
            case 't': out->type = Json::Type::kBool; out->number = 1.0; return word("true");
            case 'f': out->type = Json::Type::kBool; return word("false");
            case 'n': return word("null");
            default: return readNumber(out);
        }
    }

private:
    void skip() {
        while (at_ != end_ && (*at_ == ' ' || *at_ == '\t' || *at_ == '\n' || *at_ == '\r')) {
            ++at_;
        }
    }
    bool word(std::string_view w) {
        if (static_cast<std::size_t>(end_ - at_) < w.size() || std::string_view(at_, w.size()) != w) {
            return false;
        }
        at_ += w.size();
        return true;
    }
    bool take(char c) {
        skip();
        if (at_ == end_ || *at_ != c) {
            return false;
        }
        ++at_;
        return true;
    }
    bool readNumber(Json* out) {
        // Copied, because the text does not end with a zero.
        char digits[48];
        std::size_t n = 0;
        while (at_ != end_ && n + 1 < sizeof(digits) && (std::isdigit(static_cast<unsigned char>(*at_)) != 0 || *at_ == '-' || *at_ == '+' || *at_ == '.' || *at_ == 'e' || *at_ == 'E')) {
            digits[n++] = *at_++;
        }
        digits[n] = '\0';
        char* stop = nullptr;
        out->type = Json::Type::kNumber;
        out->number = std::strtod(digits, &stop);
        return n > 0 && stop == digits + n;
    }
    bool readText(std::string* out) {
        ++at_;
        while (at_ != end_ && *at_ != '"') {
            if (*at_ != '\\') {
                out->push_back(*at_++);
                continue;
            }
            if (++at_ == end_) {
                return false;
            }
            const char c = *at_++;
            switch (c) {
                case 'n': out->push_back('\n'); break;
                case 't': out->push_back('\t'); break;
                case 'r': out->push_back('\r'); break;
                case 'b': out->push_back('\b'); break;
                case 'f': out->push_back('\f'); break;
                case 'u':
                    if (end_ - at_ < 4) {
                        return false;
                    }
                    at_ += 4;
                    out->push_back('?');  // names with other letters still load
                    break;
                default: out->push_back(c); break;
            }
        }
        if (at_ == end_) {
            return false;
        }
        ++at_;
        return true;
    }
    bool readList(Json* out, int depth) {
        out->type = Json::Type::kList;
        ++at_;
        if (take(']')) {
            return true;
        }
        do {
            out->list.emplace_back();
            if (!read(&out->list.back(), depth + 1)) {
                return false;
            }
        } while (take(','));
        return take(']');
    }
    bool readObject(Json* out, int depth) {
        out->type = Json::Type::kObject;
        ++at_;
        if (take('}')) {
            return true;
        }
        do {
            skip();
            std::string key;
            if (at_ == end_ || *at_ != '"' || !readText(&key) || !take(':') || !read(&out->object[key], depth + 1)) {
                return false;
            }
        } while (take(','));
        return take('}');
    }

    const char* at_;
    const char* end_;
};

// ---------------------------------------------------------------- PNG

// Unpacks a zlib stream (RFC 1950 and 1951).
class Inflater {
public:
    Inflater(const uint8_t* data, std::size_t size) : data_(data), size_(size) {}

    bool run(std::vector<uint8_t>* out, std::size_t expected) {
        if (size_ < 6 || (data_[0] & 15) != 8 || (data_[0] * 256 + data_[1]) % 31 != 0) {
            return false;
        }
        at_ = 2;
        out->reserve(expected);
        bool last = false;
        while (!last && !broken_) {
            last = bits(1) == 1;
            const unsigned kind = bits(2);
            if (kind == 0) {
                // Back to the first whole byte that is not used yet.
                at_ -= static_cast<std::size_t>(count_ / 8);
                count_ = 0;
                hold_ = 0;
                if (at_ + 4 > size_) {
                    return false;
                }
                const std::size_t length = data_[at_] + data_[at_ + 1] * 256u;
                at_ += 4;
                if (at_ + length > size_ || out->size() + length > expected) {
                    return false;
                }
                out->insert(out->end(), data_ + at_, data_ + at_ + length);
                at_ += length;
            } else if (kind == 1) {
                uint8_t lengths[288 + 30];
                for (int i = 0; i < 288; ++i) {
                    lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                }
                std::fill(lengths + 288, lengths + 318, uint8_t{5});
                if (!codes(Table(lengths, 288), Table(lengths + 288, 30), out, expected)) {
                    return false;
                }
            } else if (kind == 2) {
                if (!dynamic(out, expected)) {
                    return false;
                }
            } else {
                return false;
            }
        }
        return !broken_ && out->size() == expected;
    }

private:
    struct Table {
        Table(const uint8_t* lengths, int n) {
            for (int i = 0; i < n; ++i) {
                ++count[lengths[i]];
            }
            count[0] = 0;
            int offsets[16] = {};
            for (int i = 1; i < 15; ++i) {
                offsets[i + 1] = offsets[i] + count[i];
            }
            for (int i = 0; i < n; ++i) {
                if (lengths[i] != 0) {
                    symbol[offsets[lengths[i]]++] = static_cast<uint16_t>(i);
                }
            }
            prepare();
        }
        // Short codes, read backwards as they come, are found with one look: symbol * 16 + length.
        void prepare() {
            int code = 0;
            int index = 0;
            for (int length = 1; length <= kQuick; ++length, code <<= 1) {
                for (int i = 0; i < count[length]; ++i, ++code, ++index) {
                    unsigned turned = 0;
                    for (int b = 0; b < length; ++b) {
                        turned |= ((static_cast<unsigned>(code) >> b) & 1u) << (length - 1 - b);
                    }
                    for (; turned < (1u << kQuick); turned += 1u << length) {
                        quick[turned] = static_cast<uint16_t>(symbol[index] * 16 + length);
                    }
                }
            }
        }
        static constexpr int kQuick = 10;
        int count[16] = {};
        uint16_t symbol[320] = {};
        uint16_t quick[1 << kQuick] = {};
    };

    unsigned bits(int n) {
        while (count_ < n) {
            if (at_ >= size_) {
                broken_ = true;
                return 0;
            }
            hold_ |= static_cast<uint32_t>(data_[at_++]) << count_;
            count_ += 8;
        }
        const unsigned value = hold_ & ((1u << n) - 1u);
        hold_ >>= n;
        count_ -= n;
        return value;
    }
    int next(const Table& table) {
        while (count_ <= 24 && at_ < size_) {
            hold_ |= static_cast<uint32_t>(data_[at_++]) << count_;
            count_ += 8;
        }
        if (const unsigned found = table.quick[hold_ & ((1u << Table::kQuick) - 1u)]; found != 0 && static_cast<int>(found & 15u) <= count_) {
            hold_ >>= found & 15u;
            count_ -= static_cast<int>(found & 15u);
            return static_cast<int>(found >> 4);
        }
        int code = 0;
        int first = 0;
        int index = 0;
        for (int length = 1; length < 16; ++length) {
            code |= static_cast<int>(bits(1));
            const int here = table.count[length];
            if (code - here < first) {
                return table.symbol[index + (code - first)];
            }
            index += here;
            first = (first + here) << 1;
            code <<= 1;
        }
        broken_ = true;
        return -1;
    }
    bool codes(const Table& literals, const Table& distances, std::vector<uint8_t>* out, std::size_t expected) {
        static constexpr uint16_t kLength[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
        static constexpr uint8_t kLengthBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
        static constexpr uint16_t kFar[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
        static constexpr uint8_t kFarBits[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
        while (!broken_) {
            const int symbol = next(literals);
            if (symbol == 256) {
                return true;
            }
            if (symbol < 0 || symbol > 285) {
                return false;
            }
            if (symbol < 256) {
                if (out->size() >= expected) {
                    return false;
                }
                out->push_back(static_cast<uint8_t>(symbol));
                continue;
            }
            const std::size_t length = kLength[symbol - 257] + bits(kLengthBits[symbol - 257]);
            const int code = next(distances);
            if (code < 0 || code > 29) {
                return false;
            }
            const std::size_t far = kFar[code] + bits(kFarBits[code]);
            if (far > out->size() || out->size() + length > expected) {
                return false;
            }
            for (std::size_t i = 0; i < length; ++i) {
                out->push_back((*out)[out->size() - far]);
            }
        }
        return false;
    }
    bool dynamic(std::vector<uint8_t>* out, std::size_t expected) {
        static constexpr uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        const int literals = static_cast<int>(bits(5)) + 257;
        const int distances = static_cast<int>(bits(5)) + 1;
        const int codes_ = static_cast<int>(bits(4)) + 4;
        if (literals > 286 || distances > 30) {
            return false;
        }
        uint8_t lengths[320] = {};
        for (int i = 0; i < codes_; ++i) {
            lengths[kOrder[i]] = static_cast<uint8_t>(bits(3));
        }
        const Table small(lengths, 19);
        std::fill(std::begin(lengths), std::end(lengths), uint8_t{0});
        for (int i = 0; i < literals + distances && !broken_;) {
            const int symbol = next(small);
            if (symbol < 0) {
                return false;
            }
            if (symbol < 16) {
                lengths[i++] = static_cast<uint8_t>(symbol);
                continue;
            }
            if (symbol == 16 && i == 0) {
                return false;
            }
            const uint8_t value = symbol == 16 ? lengths[i - 1] : uint8_t{0};
            int times = symbol == 16 ? 3 + static_cast<int>(bits(2)) : symbol == 17 ? 3 + static_cast<int>(bits(3)) : 11 + static_cast<int>(bits(7));
            if (i + times > literals + distances) {
                return false;
            }
            while (times-- > 0) {
                lengths[i++] = value;
            }
        }
        return !broken_ && codes(Table(lengths, literals), Table(lengths + literals, distances), out, expected);
    }

    const uint8_t* data_;
    std::size_t size_;
    std::size_t at_ = 0;
    uint32_t hold_ = 0;
    int count_ = 0;
    bool broken_ = false;
};

uint32_t big(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 24 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 8 | p[3]; }

// ---------------------------------------------------------------- buffers

struct Binary {
    const Json& root;
    const uint8_t* data;
    std::size_t size;

    bool view(int index, const uint8_t** from, std::size_t* length, std::size_t* stride) const {
        const Json& v = root["bufferViews"][static_cast<std::size_t>(index)];
        const int offset = v["byteOffset"].integer(0);
        const int bytes = v["byteLength"].integer(-1);
        const int step = v["byteStride"].integer(0);
        if (index < 0 || v["buffer"].integer(-1) != 0 || offset < 0 || bytes < 0 || step < 0 ||
            static_cast<std::size_t>(offset) + static_cast<std::size_t>(bytes) > size) {
            return false;
        }
        *from = data + offset;
        *length = static_cast<std::size_t>(bytes);
        *stride = static_cast<std::size_t>(step);
        return true;
    }

    // Numbers of an accessor, always as floats. Normalized integers become -1 to 1.
    bool numbers(int index, int wanted, std::vector<float>* out) const {
        const Json& a = root["accessors"][static_cast<std::size_t>(index)];
        if (index < 0 || a.has("sparse")) {
            return false;
        }
        const std::string& shape = a["type"].text;
        const int parts = shape == "SCALAR" ? 1 : shape == "VEC2" ? 2 : shape == "VEC3" ? 3 : shape == "VEC4" ? 4 : shape == "MAT4" ? 16 : 0;
        const int count = a["count"].integer(-1);
        const int type = a["componentType"].integer(0);
        const std::size_t bytes = type == 5120 || type == 5121 ? 1 : type == 5122 || type == 5123 ? 2 : type == 5125 || type == 5126 ? 4 : 0;
        const int offset = a["byteOffset"].integer(0);
        const uint8_t* from = nullptr;
        std::size_t length = 0;
        std::size_t stride = 0;
        if (parts == 0 || (wanted != 0 && parts != wanted) || count < 0 || count > 4000000 || bytes == 0 || offset < 0 ||
            !view(a["bufferView"].integer(-1), &from, &length, &stride)) {
            return false;
        }
        const std::size_t item = bytes * static_cast<std::size_t>(parts);
        stride = stride == 0 ? item : stride;
        if (count > 0 && static_cast<std::size_t>(offset) + stride * static_cast<std::size_t>(count - 1) + item > length) {
            return false;
        }
        const bool unit = a["normalized"].number != 0.0;
        out->resize(static_cast<std::size_t>(count) * static_cast<std::size_t>(parts));
        float* to = out->data();
        for (int i = 0; i < count; ++i) {
            const uint8_t* p = from + offset + stride * static_cast<std::size_t>(i);
            for (int k = 0; k < parts; ++k, p += bytes) {
                float value = 0.0f;
                switch (type) {
                    case 5120: { int8_t v; std::memcpy(&v, p, 1); value = unit ? std::max(-1.0f, static_cast<float>(v) / 127.0f) : static_cast<float>(v); break; }
                    case 5121: value = unit ? static_cast<float>(*p) / 255.0f : static_cast<float>(*p); break;
                    case 5122: { int16_t v; std::memcpy(&v, p, 2); value = unit ? std::max(-1.0f, static_cast<float>(v) / 32767.0f) : static_cast<float>(v); break; }
                    case 5123: { uint16_t v; std::memcpy(&v, p, 2); value = unit ? static_cast<float>(v) / 65535.0f : static_cast<float>(v); break; }
                    case 5125: { uint32_t v; std::memcpy(&v, p, 4); value = static_cast<float>(v); break; }
                    default: std::memcpy(&value, p, 4); break;
                }
                *to++ = std::isfinite(value) ? value : 0.0f;
            }
        }
        return true;
    }
};

Mat4 matrixOf(Vec3 move, Quaternion q, Vec3 grow) {
    const float size = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    const float k = size > 1e-8f ? 1.0f / size : 0.0f;
    const float x = q.x * k;
    const float y = q.y * k;
    const float z = q.z * k;
    const float w = size > 1e-8f ? q.w * k : 1.0f;
    Mat4 m = Mat4::identity();
    m.m[0] = (1.0f - 2.0f * (y * y + z * z)) * grow.x;
    m.m[1] = 2.0f * (x * y + w * z) * grow.x;
    m.m[2] = 2.0f * (x * z - w * y) * grow.x;
    m.m[4] = 2.0f * (x * y - w * z) * grow.y;
    m.m[5] = (1.0f - 2.0f * (x * x + z * z)) * grow.y;
    m.m[6] = 2.0f * (y * z + w * x) * grow.y;
    m.m[8] = 2.0f * (x * z + w * y) * grow.z;
    m.m[9] = 2.0f * (y * z - w * x) * grow.z;
    m.m[10] = (1.0f - 2.0f * (x * x + y * y)) * grow.z;
    m.m[12] = move.x;
    m.m[13] = move.y;
    m.m[14] = move.z;
    return m;
}

// Values of a channel at a time.
void sample(const GltfModel::Channel& c, float seconds, float* out) {
    const std::size_t width = c.path == GltfModel::Channel::Path::kTurn ? 4 : 3;
    const std::size_t block = c.cubic ? width * 3 : width;
    const std::size_t middle = c.cubic ? width : 0;
    const std::size_t keys = c.times.size();
    const auto it = std::upper_bound(c.times.begin(), c.times.end(), seconds);
    const auto next = static_cast<std::size_t>(it - c.times.begin());
    if (next == 0 || next == keys) {
        const std::size_t k = next == 0 ? 0 : keys - 1;
        std::copy_n(&c.values[k * block + middle], width, out);
        return;
    }
    const std::size_t i = next - 1;
    const float span = c.times[next] - c.times[i];
    const float t = span > 1e-8f ? (seconds - c.times[i]) / span : 0.0f;
    const float* a = &c.values[i * block + middle];
    const float* b = &c.values[next * block + middle];
    if (c.steps) {
        std::copy_n(a, width, out);
    } else if (c.cubic) {
        const float* leave = &c.values[i * block + 2 * width];
        const float* arrive = &c.values[next * block];
        const float t2 = t * t;
        const float t3 = t2 * t;
        for (std::size_t k = 0; k < width; ++k) {
            out[k] = (2 * t3 - 3 * t2 + 1) * a[k] + (t3 - 2 * t2 + t) * span * leave[k] + (3 * t2 - 2 * t3) * b[k] + (t3 - t2) * span * arrive[k];
        }
    } else if (width == 4) {
        const Quaternion q = slerp({a[0], a[1], a[2], a[3]}, {b[0], b[1], b[2], b[3]}, t);
        out[0] = q.x;
        out[1] = q.y;
        out[2] = q.z;
        out[3] = q.w;
    } else {
        for (std::size_t k = 0; k < width; ++k) {
            out[k] = a[k] + (b[k] - a[k]) * t;
        }
    }
}

bool fail(std::string* error, const char* why) {
    if (error != nullptr) {
        *error = why;
    }
    return false;
}

int lodOf(const std::string& name) {
    const std::size_t at = name.rfind("_LOD");
    return at != std::string::npos && at + 5 == name.size() && name[at + 4] >= '0' && name[at + 4] <= '3' ? name[at + 4] - '0' : 0;
}

}  // namespace

Quaternion slerp(Quaternion a, Quaternion b, float t) {
    float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    const float sign = cosine < 0.0f ? -1.0f : 1.0f;  // the short way
    cosine *= sign;
    float p = 1.0f - t;
    float q = t;
    if (cosine < 0.9995f) {
        const float angle = std::acos(cosine);
        const float k = 1.0f / std::sin(angle);
        p = std::sin(p * angle) * k;
        q = std::sin(q * angle) * k;
    }
    q *= sign;
    return {a.x * p + b.x * q, a.y * p + b.y * q, a.z * p + b.z * q, a.w * p + b.w * q};
}

bool decodePng(const uint8_t* data, std::size_t size, GltfPicture* out) {
    static constexpr uint8_t kSign[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (size < 45 || std::memcmp(data, kSign, 8) != 0) {
        return false;
    }
    uint32_t width = 0;
    uint32_t height = 0;
    int depth = 0;
    int type = 0;
    std::vector<uint8_t> packed;
    std::vector<uint8_t> palette;
    std::vector<uint8_t> clear;
    for (std::size_t at = 8; at + 12 <= size;) {
        const std::size_t length = big(data + at);
        const uint8_t* body = data + at + 8;
        if (length > size - at - 12) {
            return false;
        }
        const std::string_view name(reinterpret_cast<const char*>(data + at + 4), 4);
        if (name == "IHDR" && length >= 13) {
            width = big(body);
            height = big(body + 4);
            depth = body[8];
            type = body[9];
            if (body[12] != 0) {
                return false;
            }
        } else if (name == "PLTE") {
            palette.assign(body, body + length);
        } else if (name == "tRNS") {
            clear.assign(body, body + length);
        } else if (name == "IDAT") {
            packed.insert(packed.end(), body, body + length);
        } else if (name == "IEND") {
            break;
        }
        at += length + 12;
    }
    const std::size_t channels = type == 0 || type == 3 ? 1 : type == 2 ? 3 : type == 4 ? 2 : type == 6 ? 4 : 0;
    if (width == 0 || height == 0 || width > 4096 || height > 4096 || (depth != 8 && depth != 16) || channels == 0 || (type == 3 && depth != 8)) {
        return false;
    }
    const std::size_t bytes = static_cast<std::size_t>(depth / 8);
    const std::size_t step = channels * bytes;
    const std::size_t row = step * width;
    std::vector<uint8_t> raw;
    if (!Inflater(packed.data(), packed.size()).run(&raw, (row + 1) * height)) {
        return false;
    }
    out->width = static_cast<int>(width);
    out->height = static_cast<int>(height);
    out->rgba.resize(static_cast<std::size_t>(width) * height * 4);
    const std::vector<uint8_t> none(row, 0);
    const uint8_t* above = none.data();
    for (uint32_t y = 0; y < height; ++y) {
        uint8_t* line = &raw[(row + 1) * y + 1];
        const uint8_t filter = line[-1];
        for (std::size_t i = 0; i < row; ++i) {
            const int left = i >= step ? line[i - step] : 0;
            const int up = above[i];
            const int corner = i >= step ? above[i - step] : 0;
            int guess = 0;
            if (filter == 1) {
                guess = left;
            } else if (filter == 2) {
                guess = up;
            } else if (filter == 3) {
                guess = (left + up) / 2;
            } else if (filter == 4) {
                const int p = left + up - corner;
                const int a = std::abs(p - left);
                const int b = std::abs(p - up);
                const int c = std::abs(p - corner);
                guess = a <= b && a <= c ? left : b <= c ? up : corner;
            } else if (filter > 4) {
                return false;
            }
            line[i] = static_cast<uint8_t>(line[i] + guess);
        }
        above = line;
        uint8_t* to = &out->rgba[static_cast<std::size_t>(y) * width * 4];
        for (uint32_t x = 0; x < width; ++x, to += 4) {
            const uint8_t* p = line + x * step;
            if (type == 3) {
                const std::size_t i = p[0];
                if (i * 3 + 2 >= palette.size()) {
                    return false;
                }
                to[0] = palette[i * 3];
                to[1] = palette[i * 3 + 1];
                to[2] = palette[i * 3 + 2];
                to[3] = i < clear.size() ? clear[i] : 255;
            } else {
                const bool gray = channels < 3;
                to[0] = p[0];
                to[1] = gray ? p[0] : p[bytes];
                to[2] = gray ? p[0] : p[2 * bytes];
                to[3] = channels == 2 || channels == 4 ? p[(channels - 1) * bytes] : 255;
            }
        }
    }
    return true;
}

bool loadGlb(const std::vector<uint8_t>& file, GltfModel* out, std::string* error) {
    const auto word = [&file](std::size_t at) {
        uint32_t v = 0;
        std::memcpy(&v, &file[at], 4);
        return v;
    };
    if (file.size() < 28 || word(0) != 0x46546C67u || word(4) != 2) {
        return fail(error, "not a glTF 2.0 .glb file");
    }
    std::string_view text;
    const uint8_t* binary = nullptr;
    std::size_t binarySize = 0;
    for (std::size_t at = 12; at + 8 <= file.size();) {
        const std::size_t length = word(at);
        if (length > file.size() - at - 8) {
            return fail(error, "the file is cut off");
        }
        if (word(at + 4) == 0x4E4F534Au) {
            text = {reinterpret_cast<const char*>(&file[at + 8]), length};
        } else if (word(at + 4) == 0x004E4942u && binary == nullptr) {
            binary = &file[at + 8];
            binarySize = length;
        }
        at += 8 + length;
    }
    Json root;
    if (!JsonReader(text).read(&root)) {
        return fail(error, "the description is damaged");
    }
    if (!root["extensionsRequired"].list.empty()) {
        return fail(error, "needs an extension (export without Draco or other compression)");
    }
    const Binary bin{root, binary, binarySize};
    *out = GltfModel();

    // Nodes, sorted so that parents come first.
    const auto& nodes = root["nodes"].list;
    const std::size_t count = nodes.size();
    std::vector<int> parent(count, -1);
    for (std::size_t i = 0; i < count; ++i) {
        for (const Json& child : nodes[i]["children"].list) {
            const int c = child.integer(-1);
            if (c < 0 || static_cast<std::size_t>(c) >= count || parent[static_cast<std::size_t>(c)] >= 0) {
                return fail(error, "the bones are connected wrongly");
            }
            parent[static_cast<std::size_t>(c)] = static_cast<int>(i);
        }
    }
    std::vector<int> order;
    std::vector<int> placeOf(count, -1);
    for (std::size_t i = 0; i < count; ++i) {
        if (parent[i] < 0) {
            order.push_back(static_cast<int>(i));
        }
    }
    for (std::size_t k = 0; k < order.size(); ++k) {
        const auto from = static_cast<std::size_t>(order[k]);
        placeOf[from] = static_cast<int>(k);
        for (const Json& child : nodes[from]["children"].list) {
            order.push_back(child.integer(0));
        }
    }
    if (order.size() != count) {
        return fail(error, "the bones go in a circle");
    }
    for (const int from : order) {
        const Json& n = nodes[static_cast<std::size_t>(from)];
        GltfModel::Node node;
        node.name = n["name"].text;
        const int up = parent[static_cast<std::size_t>(from)];
        node.parent = up < 0 ? -1 : placeOf[static_cast<std::size_t>(up)];
        const Json& t = n["translation"];
        const Json& r = n["rotation"];
        const Json& s = n["scale"];
        node.move = {t[0].real(0.0f), t[1].real(0.0f), t[2].real(0.0f)};
        node.turn = {r[0].real(0.0f), r[1].real(0.0f), r[2].real(0.0f), r[3].real(1.0f)};
        node.grow = {s[0].real(1.0f), s[1].real(1.0f), s[2].real(1.0f)};
        if (n["matrix"].list.size() == 16) {
            const Json& m = n["matrix"];
            const Vec3 x{m[0].real(1.0f), m[1].real(0.0f), m[2].real(0.0f)};
            const Vec3 y{m[4].real(0.0f), m[5].real(1.0f), m[6].real(0.0f)};
            const Vec3 z{m[8].real(0.0f), m[9].real(0.0f), m[10].real(1.0f)};
            node.move = {m[12].real(0.0f), m[13].real(0.0f), m[14].real(0.0f)};
            node.grow = {length(x), length(y), length(z)};
            const Vec3 a = normalize(x, {1.0f, 0.0f, 0.0f});
            const Vec3 b = normalize(y, {0.0f, 1.0f, 0.0f});
            const Vec3 c = normalize(z, {0.0f, 0.0f, 1.0f});
            const float w = std::sqrt(std::max(0.0f, 1.0f + a.x + b.y + c.z)) * 0.5f;
            const auto part = [](float size, float sign) { return std::copysign(std::sqrt(std::max(0.0f, size)) * 0.5f, sign); };
            node.turn = {part(1.0f + a.x - b.y - c.z, b.z - c.y), part(1.0f - a.x + b.y - c.z, c.x - a.z), part(1.0f - a.x - b.y + c.z, a.y - b.x), w};
        }
        out->nodes.push_back(std::move(node));
    }

    // One skin for the whole character. A model without bones gets one bone per node.
    const Json& skin = root["skins"][std::size_t{0}];
    for (const Json& joint : skin["joints"].list) {
        const int j = joint.integer(-1);
        if (j < 0 || static_cast<std::size_t>(j) >= count) {
            return fail(error, "a bone is missing");
        }
        out->joints.push_back(placeOf[static_cast<std::size_t>(j)]);
    }
    if (out->joints.size() > 256) {
        return fail(error, "more than 256 bones");
    }
    out->inverse.assign(out->joints.size(), Mat4::identity());
    std::vector<float> values;
    if (skin.has("inverseBindMatrices")) {
        if (!bin.numbers(skin["inverseBindMatrices"].integer(-1), 16, &values) || values.size() < out->joints.size() * 16) {
            return fail(error, "the skin is damaged");
        }
        for (std::size_t i = 0; i < out->joints.size(); ++i) {
            std::copy_n(&values[i * 16], 16, out->inverse[i].m.begin());
        }
    }

    for (const Json& image : root["images"].list) {
        const uint8_t* from = nullptr;
        std::size_t length = 0;
        std::size_t stride = 0;
        GltfPicture picture;
        if (!bin.view(image["bufferView"].integer(-1), &from, &length, &stride) || !decodePng(from, length, &picture)) {
            return fail(error, "a picture is not a PNG inside the file (export with format PNG)");
        }
        out->pictures.push_back(std::move(picture));
    }
    const auto pictureOf = [&](const Json& use) {
        const int source = root["textures"][static_cast<std::size_t>(use["index"].integer(100000))]["source"].integer(-1);
        return source >= 0 && static_cast<std::size_t>(source) < out->pictures.size() ? source : -1;
    };
    for (const Json& m : root["materials"].list) {
        GltfMaterial material;
        const Json& pbr = m["pbrMetallicRoughness"];
        for (std::size_t i = 0; i < 4; ++i) {
            material.color[i] = pbr["baseColorFactor"][i].real(1.0f);
        }
        material.metal = pbr["metallicFactor"].real(1.0f);
        material.rough = pbr["roughnessFactor"].real(1.0f);
        material.glow = {m["emissiveFactor"][0].real(0.0f), m["emissiveFactor"][1].real(0.0f), m["emissiveFactor"][2].real(0.0f)};
        material.colorPicture = pictureOf(pbr["baseColorTexture"]);
        material.metalRoughPicture = pictureOf(pbr["metallicRoughnessTexture"]);
        material.normalPicture = pictureOf(m["normalTexture"]);
        material.glowPicture = pictureOf(m["emissiveTexture"]);
        material.cutoff = m["alphaMode"].text == "MASK" ? m["alphaCutoff"].real(0.5f) : m["alphaMode"].text == "BLEND" ? 0.4f : 0.0f;
        material.twoSided = m["doubleSided"].number != 0.0;
        material.bareHead = m["extras"]["bareHead"].number != 0.0;
        out->materials.push_back(material);
    }

    float low = 1e9f;
    float high = -1e9f;
    for (std::size_t n = 0; n < count; ++n) {
        const int meshId = nodes[n]["mesh"].integer(-1);
        if (meshId < 0) {
            continue;
        }
        const Json& mesh = root["meshes"][static_cast<std::size_t>(meshId)];
        const bool skinned = nodes[n].has("skin");
        // Parts without a skin hang on their own node, for example a sword.
        uint16_t own = 0;
        if (!skinned) {
            own = static_cast<uint16_t>(out->joints.size());
            out->joints.push_back(placeOf[n]);
            out->inverse.push_back(Mat4::identity());
        }
        for (const Json& p : mesh["primitives"].list) {
            if (p["mode"].integer(4) != 4) {
                continue;  // only triangles
            }
            GltfPart part;
            part.material = p["material"].integer(-1);
            if (part.material >= static_cast<int>(out->materials.size())) {
                return fail(error, "a material is missing");
            }
            part.lod = std::max(lodOf(nodes[n]["name"].text), lodOf(mesh["name"].text));
            const std::string both = nodes[n]["name"].text + mesh["name"].text;
            part.staff = both.find("Staff") != std::string::npos || both.find("Weapon") != std::string::npos;
            const Json& a = p["attributes"];
            if (!bin.numbers(a["POSITION"].integer(-1), 3, &values)) {
                return fail(error, "a shape is damaged");
            }
            part.vertices.resize(values.size() / 3);
            for (std::size_t i = 0; i < part.vertices.size(); ++i) {
                part.vertices[i].position = {values[i * 3], values[i * 3 + 1], values[i * 3 + 2]};
                low = std::min(low, values[i * 3 + 1]);
                high = std::max(high, values[i * 3 + 1]);
            }
            const auto take = [&](const char* name, int width, const auto& set) {
                if (!a.has(name)) {
                    return true;
                }
                if (!bin.numbers(a[name].integer(-1), width, &values) || values.size() != part.vertices.size() * static_cast<std::size_t>(width)) {
                    return false;
                }
                for (std::size_t i = 0; i < part.vertices.size(); ++i) {
                    set(part.vertices[i], &values[i * static_cast<std::size_t>(width)]);
                }
                return true;
            };
            bool bones = true;
            const auto mostBones = static_cast<float>(out->joints.size());
            const bool fine = take("NORMAL", 3, [](GltfVertex& v, const float* f) { v.normal = {f[0], f[1], f[2]}; }) &&
                              take("TANGENT", 4, [](GltfVertex& v, const float* f) { std::copy_n(f, 4, v.tangent); }) &&
                              take("TEXCOORD_0", 2, [](GltfVertex& v, const float* f) { v.u = f[0]; v.v = f[1]; }) &&
                              (!skinned || (take("JOINTS_0", 4, [&](GltfVertex& v, const float* f) {
                                                for (int k = 0; k < 4; ++k) {
                                                    bones = bones && f[k] >= 0.0f && f[k] < mostBones;
                                                    v.bone[k] = static_cast<uint16_t>(std::clamp(f[k], 0.0f, mostBones - 1.0f));
                                                }
                                            }) &&
                                            take("WEIGHTS_0", 4, [](GltfVertex& v, const float* f) {
                                                const float sum = std::max(1e-6f, f[0] + f[1] + f[2] + f[3]);
                                                for (int k = 0; k < 4; ++k) {
                                                    v.weight[k] = f[k] / sum;
                                                }
                                            })));
            if (!fine || !bones) {
                return fail(error, "a shape is damaged");
            }
            if (!skinned) {
                for (GltfVertex& v : part.vertices) {
                    v.bone[0] = own;
                }
            }
            if (p.has("indices")) {
                if (!bin.numbers(p["indices"].integer(-1), 1, &values)) {
                    return fail(error, "a shape is damaged");
                }
                part.indices.reserve(values.size());
                for (const float f : values) {
                    if (f < 0.0f || static_cast<std::size_t>(f) >= part.vertices.size()) {
                        return fail(error, "a shape is damaged");
                    }
                    part.indices.push_back(static_cast<uint32_t>(f));
                }
            } else {
                for (std::size_t i = 0; i < part.vertices.size(); ++i) {
                    part.indices.push_back(static_cast<uint32_t>(i));
                }
            }
            part.indices.resize(part.indices.size() / 3 * 3);
            out->parts.push_back(std::move(part));
        }
    }
    if (out->parts.empty()) {
        return fail(error, "there is no shape in the file");
    }
    out->height = high - low;

    for (const Json& animation : root["animations"].list) {
        GltfModel::Clip clip;
        clip.name = animation["name"].text;
        for (const Json& c : animation["channels"].list) {
            const Json& target = c["target"];
            const std::string& path = target["path"].text;
            const int node = target["node"].integer(-1);
            if (node < 0 || static_cast<std::size_t>(node) >= count || (path != "translation" && path != "rotation" && path != "scale")) {
                continue;
            }
            const Json& sampler = animation["samplers"][static_cast<std::size_t>(c["sampler"].integer(100000))];
            GltfModel::Channel channel;
            channel.node = placeOf[static_cast<std::size_t>(node)];
            channel.path = path == "rotation" ? GltfModel::Channel::Path::kTurn : path == "scale" ? GltfModel::Channel::Path::kGrow : GltfModel::Channel::Path::kMove;
            channel.steps = sampler["interpolation"].text == "STEP";
            channel.cubic = sampler["interpolation"].text == "CUBICSPLINE";
            const int width = path == "rotation" ? 4 : 3;
            if (!bin.numbers(sampler["input"].integer(-1), 1, &channel.times) || !bin.numbers(sampler["output"].integer(-1), width, &channel.values) || channel.times.empty() ||
                channel.values.size() != channel.times.size() * static_cast<std::size_t>(width) * (channel.cubic ? 3 : 1) || !std::is_sorted(channel.times.begin(), channel.times.end())) {
                return fail(error, "a clip is damaged");
            }
            clip.length = std::max(clip.length, channel.times.back());
            clip.channels.push_back(std::move(channel));
        }
        out->clips.push_back(std::move(clip));
    }
    return true;
}

int GltfModel::clip(std::initializer_list<std::string_view> words) const {
    for (const std::string_view wanted : words) {
        for (std::size_t i = 0; i < clips.size(); ++i) {
            std::string name = clips[i].name;
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (name.find(wanted) != std::string::npos) {
                return static_cast<int>(i);
            }
        }
    }
    return -1;
}

void GltfModel::pose(int first, float firstSeconds, int second, float secondSeconds, float share, std::vector<Mat4>* out) const {
    struct Place {
        Vec3 move;
        Quaternion turn;
        Vec3 grow;
    };
    // Kept from picture to picture, so posing needs no new memory.
    static thread_local std::vector<Place> state;
    static thread_local std::vector<Place> other;
    static thread_local std::vector<Mat4> world;
    const auto play = [this](int which, float seconds, std::vector<Place>* to) {
        to->resize(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            (*to)[i] = {nodes[i].move, nodes[i].turn, nodes[i].grow};
        }
        if (which < 0 || static_cast<std::size_t>(which) >= clips.size()) {
            return;
        }
        for (const Channel& c : clips[static_cast<std::size_t>(which)].channels) {
            float v[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            sample(c, seconds, v);
            Place& node = (*to)[static_cast<std::size_t>(c.node)];
            switch (c.path) {
                case Channel::Path::kMove: node.move = {v[0], v[1], v[2]}; break;
                case Channel::Path::kTurn: node.turn = {v[0], v[1], v[2], v[3]}; break;
                case Channel::Path::kGrow: node.grow = {v[0], v[1], v[2]}; break;
            }
        }
    };
    play(first, firstSeconds, &state);
    if (second >= 0 && share > 0.0f) {
        play(second, secondSeconds, &other);
        for (std::size_t i = 0; i < state.size(); ++i) {
            state[i].move = mix(state[i].move, other[i].move, share);
            state[i].grow = mix(state[i].grow, other[i].grow, share);
            state[i].turn = slerp(state[i].turn, other[i].turn, share);
        }
    }
    world.resize(state.size());
    for (std::size_t i = 0; i < state.size(); ++i) {
        const Mat4 own = matrixOf(state[i].move, state[i].turn, state[i].grow);
        world[i] = nodes[i].parent < 0 ? own : world[static_cast<std::size_t>(nodes[i].parent)] * own;
    }
    out->resize(joints.size());
    for (std::size_t i = 0; i < joints.size(); ++i) {
        (*out)[i] = world[static_cast<std::size_t>(joints[i])] * inverse[i];
    }
}

int GltfModel::lods() const {
    int most = 0;
    for (const GltfPart& part : parts) {
        most = std::max(most, part.lod);
    }
    return most + 1;
}

}  // namespace totoyo::character
