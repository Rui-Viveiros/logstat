#include "log_entry.hpp"

#include <charconv>

namespace logstat {
namespace {

// Reads characters up to (not including) `delim` and advances `pos` past it.
std::optional<std::string_view> take_until(std::string_view s, std::size_t& pos, char delim) {
    const std::size_t end = s.find(delim, pos);
    if (end == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view token = s.substr(pos, end - pos);
    pos = end + 1;
    return token;
}

void skip_spaces(std::string_view s, std::size_t& pos) {
    while (pos < s.size() && s[pos] == ' ') {
        ++pos;
    }
}

// Reads a double-quoted field, honouring backslash escapes such as \".
std::optional<std::string> take_quoted(std::string_view s, std::size_t& pos) {
    skip_spaces(s, pos);
    if (pos >= s.size() || s[pos] != '"') {
        return std::nullopt;
    }
    ++pos;
    std::string out;
    while (pos < s.size()) {
        const char c = s[pos++];
        if (c == '\\' && pos < s.size()) {
            out.push_back(s[pos++]);
        } else if (c == '"') {
            return out;
        } else {
            out.push_back(c);
        }
    }
    return std::nullopt; // unterminated quote
}

template <typename T>
std::optional<T> to_number(std::string_view s) {
    T value{};
    const auto* first = s.data();
    const auto* last = s.data() + s.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc{} || ptr != last) {
        return std::nullopt;
    }
    return value;
}

} // namespace

std::optional<LogEntry> parse_line(std::string_view line) {
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
        line.remove_suffix(1);
    }
    if (line.empty()) {
        return std::nullopt;
    }

    LogEntry e;
    std::size_t pos = 0;

    const auto ip = take_until(line, pos, ' ');
    const auto ident = take_until(line, pos, ' ');
    const auto user = take_until(line, pos, ' ');
    if (!ip || !ident || !user || ip->empty()) {
        return std::nullopt;
    }
    e.ip = std::string(*ip);
    e.user = (*user == "-") ? "" : std::string(*user);

    // Timestamp: [10/Oct/2000:13:55:36 -0700]. The hour sits after the first ':'.
    skip_spaces(line, pos);
    if (pos >= line.size() || line[pos] != '[') {
        return std::nullopt;
    }
    ++pos;
    const auto stamp = take_until(line, pos, ']');
    if (!stamp) {
        return std::nullopt;
    }
    const std::size_t colon = stamp->find(':');
    if (colon == std::string_view::npos || colon + 3 > stamp->size()) {
        return std::nullopt;
    }
    const auto hour = to_number<int>(stamp->substr(colon + 1, 2));
    if (!hour || *hour < 0 || *hour > 23) {
        return std::nullopt;
    }
    e.hour = *hour;

    // Request line: "GET /path?query HTTP/1.1"
    const auto request = take_quoted(line, pos);
    if (!request) {
        return std::nullopt;
    }
    const std::string_view req(*request);
    const std::size_t sp1 = req.find(' ');
    if (sp1 == std::string_view::npos) {
        return std::nullopt;
    }
    e.method = std::string(req.substr(0, sp1));
    std::string_view target = req.substr(sp1 + 1);
    if (const std::size_t sp2 = target.rfind(' '); sp2 != std::string_view::npos) {
        target = target.substr(0, sp2);
    }
    if (const std::size_t q = target.find('?'); q != std::string_view::npos) {
        target = target.substr(0, q);
    }
    if (target.empty()) {
        return std::nullopt;
    }
    e.path = std::string(target);

    // Status and size.
    skip_spaces(line, pos);
    const auto status = take_until(line, pos, ' ');
    std::string_view size_field;
    if (status) {
        const std::size_t end = line.find(' ', pos);
        size_field = line.substr(pos, end == std::string_view::npos ? std::string_view::npos : end - pos);
        pos = (end == std::string_view::npos) ? line.size() : end;
    } else {
        return std::nullopt;
    }
    const auto code = to_number<int>(*status);
    if (!code || *code < 100 || *code > 599) {
        return std::nullopt;
    }
    e.status = *code;
    if (size_field != "-") {
        const auto bytes = to_number<std::uint64_t>(size_field);
        if (!bytes) {
            return std::nullopt;
        }
        e.bytes = *bytes;
    }

    // Optional Combined Log Format fields.
    skip_spaces(line, pos);
    if (pos < line.size()) {
        if (auto ref = take_quoted(line, pos)) {
            e.referrer = (*ref == "-") ? "" : *ref;
            if (auto agent = take_quoted(line, pos)) {
                e.user_agent = (*agent == "-") ? "" : *agent;
            }
        }
    }
    return e;
}

} // namespace logstat
