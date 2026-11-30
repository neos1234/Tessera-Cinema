#pragma once
// Bounded, allocation-conscious parser and rotation policy for remotely supplied proxies.
// Network fetching and health checks are deliberately owned by HttpTransport's worker.
#ifdef USE_ESP32
#include "filmix_protocol.h"

#include <algorithm>
#include <string>
#include <vector>

namespace filmix {

class ProxyList {
 public:
  static constexpr size_t MAX_ENTRIES = 256;
  static constexpr size_t MAX_SOURCE_BYTES = 128 * 1024;

  bool parse(const std::string &text) {
    entries_.clear();
    cursor_ = 0;
    if (text.empty() || text.size() > MAX_SOURCE_BYTES) return false;

    size_t pos = 0;
    while (pos < text.size() && entries_.size() < MAX_ENTRIES) {
      size_t end = text.find_first_of("\r\n", pos);
      if (end == std::string::npos) end = text.size();
      std::string line = trim_(text.substr(pos, end - pos));
      pos = end + 1;
      if (line.empty() || line[0] == '#' || line[0] == ';') continue;

      // Accept explicit schemes only. Guessing a protocol from host:port is unsafe.
      HttpProxy candidate;
      if (!parse_proxy_url(line, candidate)) continue;
      const std::string key = key_(candidate);
      if (std::find(keys_.begin(), keys_.end(), key) != keys_.end()) continue;
      keys_.push_back(key);
      entries_.push_back(std::move(candidate));
    }
    return !entries_.empty();
  }

  bool empty() const { return entries_.empty(); }
  size_t size() const { return entries_.size(); }
  size_t index() const { return entries_.empty() ? 0 : cursor_ % entries_.size(); }
  const HttpProxy *current() const {
    return entries_.empty() ? nullptr : &entries_[index()];
  }
  const HttpProxy *next() {
    if (entries_.empty()) return nullptr;
    cursor_ = (cursor_ + 1) % entries_.size();
    return current();
  }
  void reset() { cursor_ = 0; }

 private:
  std::vector<HttpProxy> entries_;
  std::vector<std::string> keys_;
  size_t cursor_ = 0;

  static std::string trim_(const std::string &s) {
    size_t first = 0, last = s.size();
    while (first < last && (s[first] == ' ' || s[first] == '\t')) ++first;
    while (last > first && (s[last - 1] == ' ' || s[last - 1] == '\t')) --last;
    return s.substr(first, last - first);
  }

  static std::string key_(const HttpProxy &p) {
    // Credentials are part of identity but are never exposed in diagnostics.
    return p.scheme + "|" + p.host + "|" + std::to_string(p.port) + "|" +
           p.username + "|" + p.password;
  }
};

}  // namespace filmix
#endif  // USE_ESP32
