#pragma once
// Panel-local HTTPS transport for the Filmix website. It never calls Home Assistant or logs headers/bodies; helpers are tested in tests/test_filmix_protocol.cpp.
#ifdef USE_ESP32
#include "esp_http_client.h"

#include <cstdint>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace filmix {
struct HttpRequest {
  std::string url;
  std::string method = "GET";
  std::string body;
  std::string cookie;
  std::string referer;
  std::string content_type;
  std::string origin;
  std::string user_agent;
  std::string accept;
  std::string x_requested_with;
};
struct HttpProxy {
  bool enabled = false;
  std::string scheme = "http";
  bool remote_dns = false;
  std::string host;
  uint16_t port = 8080;
  std::string username;
  std::string password;
};


inline bool parse_proxy_url(const std::string &url, HttpProxy &out) {
  out = HttpProxy{};
  const size_t sep = url.find("://");
  if (sep == std::string::npos) return false;
  std::string scheme = url.substr(0, sep);
  std::transform(scheme.begin(), scheme.end(), scheme.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (scheme != "http" && scheme != "socks4" && scheme != "socks4a" &&
      scheme != "socks5" && scheme != "socks5h") return false;
  const std::string authority = url.substr(sep + 3);
  if (authority.empty() || authority.find_first_of("/?#\\r\\n ") != std::string::npos) return false;
  const size_t at = authority.rfind('@');
  std::string hostport = authority;
  if (at != std::string::npos) {
    const std::string auth = authority.substr(0, at);
    hostport = authority.substr(at + 1);
    const size_t colon = auth.find(':');
    auto decode = [](const std::string &s, std::string &d) {
      d.clear();
      for (size_t i=0;i<s.size();++i) {
        if (s[i]=='%') {
          if (i+2>=s.size()) return false;
          auto hex=[](char c)->int { if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; if(c>='A'&&c<='F')return c-'A'+10; return -1; };
          int a=hex(s[i+1]),b=hex(s[i+2]); if(a<0||b<0)return false;
          d.push_back(static_cast<char>((a<<4)|b)); i+=2;
        } else d.push_back(s[i]);
      }
      return d.find_first_of("\\r\\n") == std::string::npos;
    };
    if (!decode(auth.substr(0,colon), out.username)) return false;
    if (colon != std::string::npos && !decode(auth.substr(colon+1), out.password)) return false;
  }
  std::string port_text;
  if (!hostport.empty() && hostport[0]=='[') {
    const size_t close=hostport.find(']');
    if(close==std::string::npos)return false;
    out.host=hostport.substr(1,close-1);
    if(close+1<hostport.size() && hostport[close+1]==':')port_text=hostport.substr(close+2);
    else if(close+1!=hostport.size())return false;
  } else {
    const size_t colon=hostport.rfind(':');
    if(colon!=std::string::npos && hostport.find(':')==colon) {
      out.host=hostport.substr(0,colon); port_text=hostport.substr(colon+1);
    } else out.host=hostport;
  }
  if(out.host.empty() || out.host.size()>255 || out.host.find_first_of("\\r\\n ")!=std::string::npos)return false;
  unsigned long port=0;
  if(port_text.empty()) port=(scheme=="http"?8080:1080);
  else { char *end=nullptr; port=strtoul(port_text.c_str(),&end,10); if(end==port_text.c_str()||*end!='\\0'||port==0||port>65535)return false; }
  out.port=static_cast<uint16_t>(port); out.scheme=scheme;
  out.remote_dns=(scheme=="socks5h"||scheme=="socks4a");
  if(out.username.size()>128||out.password.size()>256)return false;
  out.enabled=true; return true;
}

struct HttpResponse {
  int status = 0;
  std::vector<std::pair<std::string, std::string>> headers;
  std::string body;
  std::string error;
};

// One bounded request at a time. begin() starts a worker so DNS/TLS/HTTP never block LVGL's loop.
// take() moves the completed result to the caller; all response headers (including repeated Set-Cookie) are retained.
class HttpTransport {
 public:
  void set_proxy(const HttpProxy &proxy) { proxy_ = proxy; }
  bool begin(const HttpRequest &request);
  bool busy() const;
  bool take(HttpResponse &response);

 private:
  static void task_entry(void *arg);
  static esp_err_t event_handler(esp_http_client_event_t *event);
  void run();
  bool run_via_proxy(const HttpRequest &request, HttpResponse &response);

  HttpRequest request_;
  HttpResponse response_;
  bool ready_ = false;
  bool busy_ = false;
  HttpProxy proxy_;
};
}  // namespace filmix
#endif  // USE_ESP32
