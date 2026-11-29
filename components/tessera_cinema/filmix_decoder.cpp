#include "filmix_decoder.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iterator>

namespace esphome::tessera_cinema::filmix {
namespace {

constexpr const char *GARBAGE[] = {
    "MTluMWlLQnI4OXVic2tTNXpU",
    "Mm93S0RVb0d6c3VMTkV5aE54",
    "SURhQnQwOEM5V2Y3bFlyMGVI",
    "bE5qSTlWNVUxZ01uc3h0NFFy",
    "bzl3UHQwaWk0MkdXZVM3TDdB",
};

std::string trim(const std::string &value) {
  size_t first = 0, last = value.size();
  while (first < last && std::isspace(static_cast<unsigned char>(value[first]))) ++first;
  while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1]))) --last;
  return value.substr(first, last - first);
}

bool remove_chunk(std::string &value, const std::string &chunk) {
  size_t at = value.find(chunk);
  if (at != std::string::npos) {
    value.erase(at, chunk.size());
    return true;
  }
  const size_t floor = std::max<size_t>(4, chunk.size() / 4);
  for (size_t prefix_len = chunk.size() - 1; prefix_len >= floor; --prefix_len) {
    const std::string prefix = chunk.substr(0, prefix_len);
    const std::string suffix = chunk.substr(prefix_len);
    const size_t p = value.find(prefix);
    if (p == std::string::npos) continue;
    const size_t s_rel = value.find(suffix, p + prefix_len);
    if (s_rel == std::string::npos) continue;
    const size_t s = s_rel;
    value.erase(s, suffix.size());
    value.erase(p, prefix_len);
    return true;
  }
  return false;
}

bool base64_decode(const std::string &input, std::string &output) {
  static constexpr char alphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  int accumulator = 0, bits = -8;
  output.clear();
  output.reserve(input.size() * 3 / 4);
  for (unsigned char c : input) {
    if (c == '=') break;
    if (std::isspace(c)) continue;
    const char *p = std::find(std::begin(alphabet), std::end(alphabet) - 1, c);
    if (p == std::end(alphabet) - 1) return false;
    accumulator = (accumulator << 6) | static_cast<int>(p - alphabet);
    bits += 6;
    if (bits >= 0) {
      output.push_back(static_cast<char>((accumulator >> bits) & 0xFF));
      bits -= 8;
    }
  }
  return !output.empty();
}

int quality_height(const std::string &label) {
  std::string upper = label;
  std::transform(upper.begin(), upper.end(), upper.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  if (upper.find("4K") != std::string::npos || upper.find("UHD") != std::string::npos) return 2160;
  for (size_t i = 0; i < upper.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(upper[i]))) continue;
    int number = 0;
    while (i < upper.size() && std::isdigit(static_cast<unsigned char>(upper[i]))) {
      number = number * 10 + (upper[i++] - '0');
      if (number > 10000) return 0;
    }
    return number;
  }
  return 0;
}

}  // namespace

bool decode_hash2(const std::string &encoded, std::string &decoded, std::string &error) {
  decoded.clear();
  error.clear();
  if (encoded.rfind("#2", 0) != 0) {
    error = "not a Filmix #2 payload";
    return false;
  }

  std::string payload = encoded.substr(2);
  size_t pos = 0;
  while ((pos = payload.find(":<:", pos)) != std::string::npos) payload.erase(pos, 3);
  pos = 0;
  while ((pos = payload.find(": <:", pos)) != std::string::npos) payload.erase(pos, 4);

  for (const char *chunk : GARBAGE) {
    if (!remove_chunk(payload, chunk)) {
      error = "Filmix player encoding changed; decoder update required";
      return false;
    }
  }

  if (payload.size() % 4 == 1) {
    error = "invalid Filmix base64 length";
    return false;
  }
  while (payload.size() % 4) payload.push_back('=');
  if (!base64_decode(payload, decoded)) {
    error = "invalid Filmix base64 payload";
    decoded.clear();
    return false;
  }
  for (unsigned char c : decoded) {
    if (c < 0x20 && c != '\t' && c != '\n' && c != '\r') {
      error = "decoded Filmix payload is not text";
      decoded.clear();
      return false;
    }
    if (c == 0x7F) {
      error = "decoded Filmix payload contains control bytes";
      decoded.clear();
      return false;
    }
  }
  return true;
}

std::vector<QualityLink> parse_quality_links(const std::string &file_field) {
  std::vector<QualityLink> links;
  size_t pos = 0;
  while ((pos = file_field.find('[', pos)) != std::string::npos) {
    const size_t label_end = file_field.find(']', pos + 1);
    if (label_end == std::string::npos) break;
    const size_t next = file_field.find('[', label_end + 1);
    const size_t comma = file_field.find(',', label_end + 1);
    size_t url_end = std::min(next == std::string::npos ? file_field.size() : next,
                              comma == std::string::npos ? file_field.size() : comma);
    const std::string label = trim(file_field.substr(pos + 1, label_end - pos - 1));
    const std::string url = trim(file_field.substr(label_end + 1, url_end - label_end - 1));
    const int height = quality_height(label);
    if (height > 0 && (url.rfind("https://", 0) == 0 || url.rfind("http://", 0) == 0)) {
      auto existing = std::find_if(links.begin(), links.end(),
                                   [height](const QualityLink &item) { return item.height == height; });
      if (existing == links.end()) links.push_back({height, url});
      else existing->url = url;
    }
    pos = url_end;
  }
  std::sort(links.begin(), links.end(),
            [](const QualityLink &a, const QualityLink &b) { return a.height < b.height; });
  return links;
}

}  // namespace esphome::tessera_cinema::filmix
