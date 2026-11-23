#include "m2/assets/SubImage.h"

#include <charconv>
#include <string_view>
#include <utility>

namespace m2::assets {
namespace {

bool Fail(std::string& error, const char* reason) {
    error = reason;
    return false;
}

std::string_view Trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos)
        return {};
    const auto last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

bool Number(std::string_view text, std::uint32_t& value) {
    if (text.empty())
        return false;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size() && value <= 16384;
}

bool ImagePath(std::string_view value, std::string& path) {
    if (value.size() < 3 || value.front() != '"' || value.back() != '"')
        return false;
    value.remove_prefix(1);
    value.remove_suffix(1);
    if (value.empty() || value.size() > 1024)
        return false;
    path.reserve(value.size());
    for (unsigned char character : value) {
        if (character < 32 || character == 127 || character == ':' || character == '"')
            return false;
        path.push_back(character == '\\' ? '/' : static_cast<char>(character));
    }
    std::string_view remaining(path);
    while (true) {
        const auto end = remaining.find('/');
        const auto component = remaining.substr(0, end);
        if (component.empty() || component == "." || component == "..")
            return false;
        if (end == std::string_view::npos)
            break;
        remaining.remove_prefix(end + 1);
    }
    return true;
}

} // namespace

bool ParseSubImage(const void* data, std::size_t size, SubImageDescriptor& output,
                   std::string& error) {
    output = {};
    error.clear();
    if (!data || !size || size > 64u * 1024u)
        return Fail(error, "Empty or oversized subimage descriptor");
    std::string_view text(static_cast<const char*>(data), size);
    if (text.find('\0') != std::string_view::npos)
        return Fail(error, "Embedded NUL in subimage descriptor");
    SubImageDescriptor parsed;
    unsigned fields = 0;
    while (!text.empty()) {
        const auto lineEnd = text.find('\n');
        const auto line = Trim(text.substr(0, lineEnd));
        if (lineEnd == std::string_view::npos)
            text = {};
        else
            text.remove_prefix(lineEnd + 1);
        if (line.empty() || line.front() == '#')
            continue;
        const auto separator = line.find_first_of(" \t");
        if (separator == std::string_view::npos)
            return Fail(error, "Missing subimage field value");
        const auto key = line.substr(0, separator);
        const auto value = Trim(line.substr(separator + 1));
        unsigned bit = 0;
        bool valid = false;
        if (key == "title") {
            bit = 1;
            valid = value == "subImage";
        } else if (key == "version") {
            bit = 2;
            valid = value == "1.0" || value == "2.0";
        } else if (key == "image") {
            bit = 4;
            valid = ImagePath(value, parsed.image);
        } else if (key == "left") {
            bit = 8;
            valid = Number(value, parsed.left);
        } else if (key == "top") {
            bit = 16;
            valid = Number(value, parsed.top);
        } else if (key == "right") {
            bit = 32;
            valid = Number(value, parsed.right);
        } else if (key == "bottom") {
            bit = 64;
            valid = Number(value, parsed.bottom);
        } else {
            return Fail(error, "Unknown subimage field");
        }
        if (!valid || (fields & bit))
            return Fail(error, "Invalid or duplicate subimage field");
        fields |= bit;
    }
    if (fields != 127)
        return Fail(error, "Missing required subimage fields");
    if (parsed.right <= parsed.left || parsed.bottom <= parsed.top)
        return Fail(error, "Empty or inverted subimage rectangle");
    output = std::move(parsed);
    return true;
}

bool ValidateSubImageBounds(const SubImageDescriptor& descriptor,
                            std::uint32_t textureWidth, std::uint32_t textureHeight,
                            std::string& error) {
    error.clear();
    if (descriptor.right <= descriptor.left || descriptor.bottom <= descriptor.top ||
        descriptor.right > textureWidth || descriptor.bottom > textureHeight)
        return Fail(error, "Subimage rectangle exceeds decoded atlas bounds");
    return true;
}

} // namespace m2::assets
