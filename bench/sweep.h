#pragma once
#include "../ldv_stream.h"
#include <string>

// Preserve the full label in CSVs. Only matched compacting
// modes accept a suffix, e.g. compact256-flat@12.5.
inline ldv_stream::CompactionLimit parseLimit(std::string &method) {
    auto sep = method.find('@');
    if (sep == std::string::npos) return {};
    auto limit = ldv_stream::CompactionLimit(method.substr(sep + 1));
    method.resize(sep);
    if (method != "compact256-flat" && method != "bk-compact-flat" &&
        method != "fenwick-compact-flat" && method != "bk256" && method != "fenwick256")
        throw std::invalid_argument("threshold on non-sweep method");
    return limit;
}
