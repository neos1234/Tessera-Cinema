#pragma once

#include <string>
#include <vector>

namespace esphome::tessera_cinema::filmix {

struct QualityLink {
  int height{0};
  std::string url;
};

// Decodes Filmix's website player "#2" envelope. Returns false on an unknown
// or malformed payload; callers must not try to play a partially decoded URL.
bool decode_hash2(const std::string &encoded, std::string &decoded, std::string &error);

// Parses entries such as "[1080p]https://cdn/...mp4,[720p]https://...".
std::vector<QualityLink> parse_quality_links(const std::string &file_field);

}  // namespace esphome::tessera_cinema::filmix
