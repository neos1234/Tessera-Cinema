// Panel-local HTTPS transport; same-origin and cookie helper coverage: tests/test_filmix_protocol.cpp.
#ifdef USE_ESP32
#include "filmix_http.h"
#include "filmix_protocol.h"
#include "filmix_proxy_manager.h"

#include "esphome/components/network/util.h"
#include "esp_crt_bundle.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/inet.h"
#include "esp_log.h"
#include "esp_heap_caps.h"

#include <cerrno>
#include <cstdlib>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "mbedtls/ssl.h"
#include "mbedtls/error.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <mutex>
#include "esp_timer.h"

#include "esp_http_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace filmix {
namespace {
static const char *const TAG = "filmix_proxy";
constexpr size_t MAX_BODY = 256 * 1024;
constexpr size_t MAX_REQUEST_BODY = 16 * 1024;
constexpr size_t MAX_REQUEST_URL = 2048;
constexpr size_t MAX_REQUEST_COOKIE = 2048;
constexpr size_t MAX_HEADERS = 48;
constexpr size_t MAX_HEADER_BYTES = 4096;
constexpr uint32_t REQUEST_TIMEOUT_MS = 15000;
constexpr size_t MIN_TLS_INTERNAL_BLOCK = 160U * 1024U;
// Match the exact capability mask seen in the failed 131073-byte allocation:
// MALLOC_CAP_INTERNAL | MALLOC_CAP_DEFAULT == 0x1800 on ESP-IDF 5.5.5.
constexpr uint32_t TLS_HEAP_CAPS = MALLOC_CAP_INTERNAL | MALLOC_CAP_DEFAULT;

void log_tls_memory(const char *stage) {
  const size_t free_bytes = heap_caps_get_free_size(TLS_HEAP_CAPS);
  const size_t largest = heap_caps_get_largest_free_block(TLS_HEAP_CAPS);
  ESP_LOGI(TAG, "stage=%s tls_heap_free=%u largest_block=%u tls_heap_min_free=%u",
           stage, static_cast<unsigned>(free_bytes), static_cast<unsigned>(largest),
           static_cast<unsigned>(heap_caps_get_minimum_free_size(TLS_HEAP_CAPS)));
}

bool tls_memory_preflight(const char *stage) {
  log_tls_memory(stage);
  const size_t largest = heap_caps_get_largest_free_block(TLS_HEAP_CAPS);
  if (largest < MIN_TLS_INTERNAL_BLOCK) {
    ESP_LOGE(TAG, "stage=%s result=skipped reason=internal_fragmentation largest_block=%u required=%u",
             stage, static_cast<unsigned>(largest),
             static_cast<unsigned>(MIN_TLS_INTERNAL_BLOCK));
    return false;
  }
  return true;
}

void log_network_diagnostics() {
  ESP_LOGI(TAG, "network_diag connected=%s", esphome::network::is_connected() ? "yes" : "no");
  esp_netif_t *netif = esp_netif_get_default_netif();
  if (netif == nullptr) {
    ESP_LOGW(TAG, "network_diag default_netif=none");
  } else {
    esp_netif_ip_info_t info = {};
    const esp_err_t ip_err = esp_netif_get_ip_info(netif, &info);
    if (ip_err == ESP_OK) {
      ESP_LOGI(TAG, "network_diag ipv4=" IPSTR " netmask=" IPSTR " gateway=" IPSTR,
               IP2STR(&info.ip), IP2STR(&info.netmask), IP2STR(&info.gw));
    } else {
      ESP_LOGW(TAG, "network_diag ip_info_error=%s", esp_err_to_name(ip_err));
    }
    const esp_netif_dns_type_t dns_types[] = {ESP_NETIF_DNS_MAIN, ESP_NETIF_DNS_BACKUP};
    const char *dns_names[] = {"main", "backup"};
    for (size_t i = 0; i < 2; ++i) {
      esp_netif_dns_info_t dns = {};
      const esp_err_t dns_err = esp_netif_get_dns_info(netif, dns_types[i], &dns);
      if (dns_err == ESP_OK && dns.ip.type == ESP_IPADDR_TYPE_V4) {
        ESP_LOGI(TAG, "network_diag dns_%s=" IPSTR, dns_names[i], IP2STR(&dns.ip.u_addr.ip4));
      } else if (dns_err == ESP_OK) {
        ESP_LOGI(TAG, "network_diag dns_%s=non_ipv4", dns_names[i]);
      } else {
        ESP_LOGW(TAG, "network_diag dns_%s_error=%s", dns_names[i], esp_err_to_name(dns_err));
      }
    }
  }
  wifi_ap_record_t ap = {};
  const esp_err_t wifi_err = esp_wifi_sta_get_ap_info(&ap);
  if (wifi_err == ESP_OK) {
    ESP_LOGI(TAG, "network_diag wifi_ssid=%.*s rssi=%d channel=%u",
             static_cast<int>(sizeof(ap.ssid)), reinterpret_cast<const char *>(ap.ssid),
             static_cast<int>(ap.rssi), static_cast<unsigned>(ap.primary));
  } else {
    ESP_LOGW(TAG, "network_diag wifi_ap_info_error=%s", esp_err_to_name(wifi_err));
  }
}
std::mutex transport_mutex;
struct EventContext {
  HttpResponse *response;
  size_t header_bytes = 0;
  bool overflow = false;
};
void erase_secret(std::string &value) {
  if (!value.empty()) {
    volatile char *bytes = &value[0];
    for (size_t i = 0; i < value.size(); ++i) bytes[i] = 0;
  }
  value.clear();
}

bool valid_proxy(const HttpProxy &proxy) {
  return proxy.enabled && !proxy.host.empty() && proxy.port != 0 && proxy.host.size() <= 255;
}
bool parse_https_url(const std::string &url, std::string &host, std::string &path) {
  constexpr char prefix[] = "https://";
  if (url.rfind(prefix, 0) != 0) return false;
  const size_t host_start = sizeof(prefix) - 1, slash = url.find('/', host_start);
  const size_t end = slash == std::string::npos ? url.size() : slash;
  host = url.substr(host_start, end - host_start); path = slash == std::string::npos ? "/" : url.substr(slash);
  return !host.empty() && host.size() <= 255 && host.find_first_of("\r\n") == std::string::npos &&
         !path.empty() && path.find_first_of("\r\n") == std::string::npos;
}
bool connect_socket(const std::string &host, uint16_t port, int &sock) {
  sock = -1; char port_text[8]; snprintf(port_text, sizeof(port_text), "%u", static_cast<unsigned>(port));
  addrinfo hints = {}; hints.ai_socktype = SOCK_STREAM; hints.ai_family = AF_UNSPEC; addrinfo *res = nullptr;
  if (getaddrinfo(host.c_str(), port_text, &hints, &res) != 0) return false;
  for (addrinfo *p = res; p != nullptr; p = p->ai_next) {
    const int fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol); if (fd < 0) continue;
    timeval tv = {}; tv.tv_sec = REQUEST_TIMEOUT_MS / 1000; tv.tv_usec = (REQUEST_TIMEOUT_MS % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) { sock = fd; freeaddrinfo(res); return true; }
    close(fd);
  }
  freeaddrinfo(res); return false;
}
int tls_send(void *ctx, const unsigned char *data, size_t len) {
  const int sock = *static_cast<int *>(ctx); const int ret = send(sock, data, len, 0);
  if (ret >= 0) return ret; if (errno == EAGAIN || errno == EWOULDBLOCK) return MBEDTLS_ERR_SSL_TIMEOUT;
  return -1;
}
int tls_recv(void *ctx, unsigned char *data, size_t len) {
  const int sock = *static_cast<int *>(ctx); const int ret = recv(sock, data, len, 0);
  if (ret > 0) return ret; if (ret == 0) return MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY;
  if (errno == EAGAIN || errno == EWOULDBLOCK) return MBEDTLS_ERR_SSL_TIMEOUT;
  return -1;
}
bool socket_send_all(int sock, const std::string &data) {
  size_t sent = 0; while (sent < data.size()) { const ssize_t n = send(sock, data.data()+sent, data.size()-sent, 0); if (n <= 0) return false; sent += n; } return true;
}
bool read_until_headers(int sock, std::string &data) {
  char buffer[1024];
  while (data.find("\r\n\r\n") == std::string::npos && data.size() < MAX_HEADER_BYTES + 16) {
    const ssize_t n = recv(sock, buffer, sizeof(buffer), 0); if (n <= 0) return false; data.append(buffer, static_cast<size_t>(n));
  }
  return data.find("\r\n\r\n") != std::string::npos;
}
bool decode_chunked(const std::string &encoded, std::string &decoded) {
  size_t pos = 0;
  while (pos < encoded.size()) {
    const size_t line_end = encoded.find("\r\n", pos); if (line_end == std::string::npos || line_end-pos > 32) return false;
    const std::string size_text = encoded.substr(pos, line_end-pos); char *end = nullptr;
    const unsigned long size = strtoul(size_text.c_str(), &end, 16); if (end == size_text.c_str()) return false;
    pos = line_end + 2; if (size == 0) return true;
    if (size > MAX_BODY-decoded.size() || pos+size+2 > encoded.size()) return false;
    decoded.append(encoded, pos, size); pos += size; if (encoded.compare(pos, 2, "\r\n") != 0) return false; pos += 2;
  }
  return false;
}

bool socket_read_exact(int sock, char *out, size_t length) {
  size_t got=0;
  while(got<length) { const ssize_t n=recv(sock,out+got,length-got,0); if(n<=0)return false; got+=static_cast<size_t>(n); }
  return true;
}
bool socks_tunnel(int sock, const HttpProxy &proxy, const std::string &host, uint16_t port, std::string &error) {
  if(proxy.scheme=="socks5" || proxy.scheme=="socks5h") {
    const char greeting[] = {5, 1, 0};
    char reply[2] = {};
    if(!socket_send_all(sock,std::string(greeting, sizeof(greeting))) ||
       !socket_read_exact(sock,reply,2) || reply[0]!=5 || reply[1]!=0) {
      error = "SOCKS5: сервер не принимает соединения без авторизации";
      return false;
    }
    std::string req;req.push_back(5);req.push_back(1);req.push_back(0);
    if(proxy.remote_dns) {
      if(host.empty()||host.size()>255){error="SOCKS5: недопустимое доменное имя";return false;}
      req.push_back(3);req.push_back(static_cast<char>(host.size()));req+=host;
    } else {
      addrinfo hints={};hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;addrinfo *res=nullptr;
      if(getaddrinfo(host.c_str(),nullptr,&hints,&res)!=0||!res){if(res)freeaddrinfo(res);error="SOCKS5: локальный DNS не разрешил адрес назначения";return false;}
      const auto *a=reinterpret_cast<const sockaddr_in *>(res->ai_addr);
      req.push_back(1);req.append(reinterpret_cast<const char *>(&a->sin_addr),4);freeaddrinfo(res);
    }
    req.push_back(static_cast<char>(port>>8));req.push_back(static_cast<char>(port&255));
    char head[4]={};if(!socket_send_all(sock,req)||!socket_read_exact(sock,head,4)||head[0]!=5||head[1]!=0){error="SOCKS5: сервер отклонил соединение, код "+std::to_string(static_cast<unsigned char>(head[1]));return false;}
    size_t tail=head[3]==1?4:(head[3]==4?16:0);
    if(head[3]==3){char n=0;if(!socket_read_exact(sock,&n,1)){error="SOCKS5: неполный ответ";return false;}tail=static_cast<unsigned char>(n);}
    char discard[18];if(tail+2>sizeof(discard)||!socket_read_exact(sock,discard,tail+2)){error="SOCKS5: неполный адрес ответа";return false;}
    return true;
  }
  if(proxy.scheme=="socks4"||proxy.scheme=="socks4a") {
    std::string req;req.push_back(4);req.push_back(1);req.push_back(static_cast<char>(port>>8));req.push_back(static_cast<char>(port&255));
    if(proxy.remote_dns) {req.append("\0\0\0\1",4);}
    else {
      addrinfo hints={};hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;addrinfo *res=nullptr;
      if(getaddrinfo(host.c_str(),nullptr,&hints,&res)!=0||!res){if(res)freeaddrinfo(res);error="SOCKS4: локальный DNS не разрешил адрес назначения";return false;}
      const auto *a=reinterpret_cast<const sockaddr_in *>(res->ai_addr);req.append(reinterpret_cast<const char *>(&a->sin_addr),4);freeaddrinfo(res);
    }
    req.push_back(0);if(proxy.remote_dns){req+=host;req.push_back(0);}
    char reply[8]={};if(!socket_send_all(sock,req)||!socket_read_exact(sock,reply,8)||static_cast<unsigned char>(reply[1])!=90){error="SOCKS4: сервер отклонил соединение";return false;}
    return true;
  }
  error="Неизвестный протокол прокси";return false;
}

bool parse_http_response(const std::string &raw, HttpResponse &response) {
  const size_t header_end = raw.find("\r\n\r\n"); if (header_end == std::string::npos || header_end > MAX_HEADER_BYTES) return false;
  const size_t status_end = raw.find("\r\n"); if (status_end == std::string::npos) return false;
  const size_t first_space = raw.find(' '); if (first_space == std::string::npos || first_space > status_end) return false;
  response.status = atoi(raw.substr(first_space+1, status_end-first_space-1).c_str());
  size_t line=status_end+2, header_bytes=0;
  while (line < header_end) {
    const size_t end=raw.find("\r\n",line); if(end==std::string::npos||end==line) break;
    const size_t colon=raw.find(':',line); if(colon==std::string::npos||colon>end) return false;
    std::string name=raw.substr(line,colon-line); std::transform(name.begin(),name.end(),name.begin(),[](unsigned char ch){return static_cast<char>(std::tolower(ch));});
    std::string value=raw.substr(colon+1,end-colon-1); while(!value.empty()&&(value.front()==' '||value.front()=='\t')) value.erase(value.begin());
    if(response.headers.size()>=MAX_HEADERS||header_bytes+name.size()+value.size()>MAX_HEADER_BYTES) return false;
    response.headers.emplace_back(std::move(name),std::move(value)); header_bytes+=response.headers.back().first.size()+response.headers.back().second.size(); line=end+2;
  }
  std::string transfer_encoding, content_length;
  for(const auto &h:response.headers){if(h.first=="transfer-encoding")transfer_encoding=h.second;if(h.first=="content-length")content_length=h.second;}
  const size_t body_start=header_end+4; const std::string encoded=raw.substr(body_start);
  if(transfer_encoding.find("chunked")!=std::string::npos) return decode_chunked(encoded,response.body);
  if(!content_length.empty()){const size_t length=strtoul(content_length.c_str(),nullptr,10);if(length>MAX_BODY||encoded.size()<length)return false;response.body.assign(encoded.data(),length);return true;}
  if(encoded.size()>MAX_BODY)return false; response.body=encoded; return true;
}
}  // namespace

bool HttpTransport::refresh_proxy_list() {
  log_network_diagnostics();
  constexpr const char *SOURCE =
      "https://raw.githubusercontent.com/stormsia/proxy-list/main/working_proxies.txt";
  HttpResponse source_response;
  EventContext context{&source_response};
  esp_http_client_config_t config = {};
  config.url = SOURCE;
  config.method = HTTP_METHOD_GET;
  config.timeout_ms = REQUEST_TIMEOUT_MS;
  config.disable_auto_redirect = true;
  config.event_handler = &HttpTransport::event_handler;
  config.user_data = &context;
  config.buffer_size = 1024;
#if CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
  config.crt_bundle_attach = esp_crt_bundle_attach;
#endif
  esp_http_client_handle_t client = esp_http_client_init(&config);
  if (client == nullptr) { ESP_LOGE(TAG, "stage=proxy_list result=failed reason=http_client_init"); return false; }
  const bool tls_ready = tls_memory_preflight("proxy_list_tls_preflight");
  const esp_err_t err = tls_ready ? esp_http_client_perform(client) : ESP_ERR_NO_MEM;
  const int status = tls_ready ? esp_http_client_get_status_code(client) : 0;
  const int transport_errno = esp_http_client_get_errno(client);
  ESP_LOGI(TAG, "stage=proxy_list_fetch esp_err=%s http_status=%d errno=%d bytes=%u overflow=%s",
           esp_err_to_name(err), status, transport_errno,
           static_cast<unsigned>(source_response.body.size()), context.overflow ? "yes" : "no");
  esp_http_client_cleanup(client);
  if (err != ESP_OK || context.overflow || status < 200 || status >= 300 ||
      source_response.body.empty()) {
    ESP_LOGW(TAG, "stage=proxy_list result=failed status=%d", status);
    return false;
  }
  ProxyList parsed;
  if (!parsed.parse(source_response.body)) {
    ESP_LOGW(TAG, "stage=proxy_list result=invalid");
    return false;
  }
  proxy_list_ = std::move(parsed);
  proxy_list_loaded_ms_ = static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
  ESP_LOGI(TAG, "stage=proxy_list result=ok count=%u", static_cast<unsigned>(proxy_list_.size()));
  return true;
}

bool HttpTransport::begin(const HttpRequest &request) {
  if (request.url.rfind("https://", 0) != 0 || request.url.size() > MAX_REQUEST_URL ||
      request.body.size() > MAX_REQUEST_BODY || request.cookie.size() > MAX_REQUEST_COOKIE ||
      request.referer.size() > MAX_REQUEST_URL || request.content_type.size() > 128 || request.origin.size() > MAX_REQUEST_URL ||
      request.user_agent.size() > 256 || request.accept.size() > 256 || request.x_requested_with.size() > 64 ||
      request.url.find_first_of("\r\n") != std::string::npos ||
      (request.method != "GET" && request.method != "POST") ||
      (request.method == "GET" && !request.body.empty())) return false;
  // A session cookie is sent only to the same origin as its page/API Referer.
  if (!request.cookie.empty() &&
      (request.referer.empty() || !detail::same_origin(request.referer, request.url))) return false;
  if (request.cookie.find_first_of("\r\n") != std::string::npos ||
      request.referer.find_first_of("\r\n") != std::string::npos ||
      request.content_type.find_first_of("\r\n") != std::string::npos ||
      request.origin.find_first_of("\r\n") != std::string::npos ||
      request.user_agent.find_first_of("\r\n") != std::string::npos ||
      request.accept.find_first_of("\r\n") != std::string::npos ||
      request.x_requested_with.find_first_of("\r\n") != std::string::npos) return false;
  {
    std::lock_guard<std::mutex> guard(transport_mutex);
    if (busy_) return false;
    request_ = request;
    response_ = HttpResponse{};
    ready_ = false;
    busy_ = true;
  }
  TaskHandle_t task = nullptr;
  if (xTaskCreate(&HttpTransport::task_entry, "filmix_https", 12288, this, 4, &task) != pdPASS) {
    std::lock_guard<std::mutex> guard(transport_mutex);
    erase_secret(request_.body);
    erase_secret(request_.cookie);
    erase_secret(request_.referer);
    busy_ = false;
    response_.error = "Не удалось запустить HTTPS-поток";
    ready_ = true;
    return false;
  }
  return true;
}

bool HttpTransport::busy() const {
  std::lock_guard<std::mutex> guard(transport_mutex);
  return busy_;
}

bool HttpTransport::take(HttpResponse &response) {
  std::lock_guard<std::mutex> guard(transport_mutex);
  if (!ready_) return false;
  response = std::move(response_);
  response_ = HttpResponse{};
  ready_ = false;
  return true;
}

void HttpTransport::task_entry(void *arg) {
  auto *self = static_cast<HttpTransport *>(arg);
  self->run();
  vTaskDelete(nullptr);
}

esp_err_t HttpTransport::event_handler(esp_http_client_event_t *evt) {
  if (evt == nullptr || evt->user_data == nullptr) return ESP_OK;
  auto *ctx = static_cast<EventContext *>(evt->user_data);
  auto &response = *ctx->response;
  if (evt->event_id == HTTP_EVENT_ON_HEADER && evt->header_key && evt->header_value) {
    const size_t n = strlen(evt->header_key) + strlen(evt->header_value);
    if (response.headers.size() >= MAX_HEADERS || ctx->header_bytes + n > MAX_HEADER_BYTES) {
      ctx->overflow = true;
      return ESP_FAIL;
    }
    std::string name(evt->header_key);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    response.headers.emplace_back(std::move(name), evt->header_value);
    ctx->header_bytes += n;
  } else if (evt->event_id == HTTP_EVENT_ON_DATA && evt->data && evt->data_len > 0) {
    const size_t count = static_cast<size_t>(evt->data_len);
    if (response.body.size() + count > MAX_BODY) {
      ctx->overflow = true;
      return ESP_FAIL;
    }
    response.body.append(static_cast<const char *>(evt->data), count);
  }
  return ESP_OK;
}

void HttpTransport::run() {
  HttpRequest request;
  {
    std::lock_guard<std::mutex> guard(transport_mutex);
    request = request_;
  }
  HttpResponse result;
  log_network_diagnostics();
  if (!esphome::network::is_connected()) {
    result.error = "Сеть: панель не подключена к Wi-Fi";
    ESP_LOGE(TAG, "stage=network result=failed reason=not_connected");
  } else if (proxy_.enabled && !valid_proxy(proxy_)) {
    result.error = "Некорректная строка прокси: проверьте схему, адрес и порт";
  } else if (auto_proxy_) {
    const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
    constexpr uint32_t PROXY_REFRESH_MS = 6U * 60U * 60U * 1000U;
    if (proxy_list_.empty() || now - proxy_list_loaded_ms_ >= PROXY_REFRESH_MS) {
      refresh_proxy_list();
    }
    if (proxy_list_.empty()) {
      result.error = "Автопрокси: список прокси недоступен";
    } else {
      const size_t attempts = std::min<size_t>(8, proxy_list_.size());
      for (size_t i = 0; i < attempts; ++i) {
        const HttpProxy *candidate = i == 0 ? proxy_list_.current() : proxy_list_.next();
        if (candidate == nullptr) break;
        proxy_ = *candidate;
        result = HttpResponse{};
        ESP_LOGI(TAG, "stage=proxy_try index=%u total=%u protocol=%s",
                 static_cast<unsigned>(proxy_list_.index()),
                 static_cast<unsigned>(proxy_list_.size()), proxy_.scheme.c_str());
        if (run_via_proxy(request, result)) {
          ESP_LOGI(TAG, "stage=proxy_select result=ok index=%u status=%d",
                   static_cast<unsigned>(proxy_list_.index()), result.status);
          break;
        }
        ESP_LOGW(TAG, "stage=proxy_try result=failed index=%u", static_cast<unsigned>(proxy_list_.index()));
      }
      if (!result.error.empty())
        ESP_LOGE(TAG, "stage=request result=failed detail=%s", result.error.c_str());
    }
  } else if (valid_proxy(proxy_)) {
    ESP_LOGI(TAG, "stage=proxy_start host=%s port=%u", proxy_.host.c_str(),
             static_cast<unsigned>(proxy_.port));
    if (!run_via_proxy(request, result) && result.error.empty()) result.error = "Прокси: неизвестная ошибка";
    if (result.error.empty())
      ESP_LOGI(TAG, "stage=request result=ok http_status=%d", result.status);
    else
      ESP_LOGE(TAG, "stage=request result=failed detail=%s", result.error.c_str());
  } else {
    EventContext context{&result};
    esp_http_client_config_t config = {};
    config.url = request.url.c_str();
    config.method = request.method == "POST" ? HTTP_METHOD_POST : HTTP_METHOD_GET;
    config.timeout_ms = REQUEST_TIMEOUT_MS;
    config.disable_auto_redirect = true;
    config.max_redirection_count = 0;
    config.event_handler = &HttpTransport::event_handler;
    config.user_data = &context;
    config.buffer_size = 1024;
#if CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    config.crt_bundle_attach = esp_crt_bundle_attach;
#endif
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
      result.error = "Не удалось запустить HTTPS-клиент";
    } else {
      if (!request.cookie.empty())
        esp_http_client_set_header(client, "Cookie", request.cookie.c_str());
      if (!request.referer.empty())
        esp_http_client_set_header(client, "Referer", request.referer.c_str());
      if (!request.content_type.empty())
        esp_http_client_set_header(client, "Content-Type", request.content_type.c_str());
      if (!request.origin.empty()) esp_http_client_set_header(client, "Origin", request.origin.c_str());
      if (!request.user_agent.empty()) esp_http_client_set_header(client, "User-Agent", request.user_agent.c_str());
      if (!request.accept.empty()) esp_http_client_set_header(client, "Accept", request.accept.c_str());
      if (!request.x_requested_with.empty())
        esp_http_client_set_header(client, "X-Requested-With", request.x_requested_with.c_str());
      if (request.method == "POST")
        esp_http_client_set_post_field(client, request.body.data(), request.body.size());
      const bool tls_ready = tls_memory_preflight("direct_tls_preflight");
      const esp_err_t err = tls_ready ? esp_http_client_perform(client) : ESP_ERR_NO_MEM;
      result.status = tls_ready ? esp_http_client_get_status_code(client) : 0;
      if (!tls_ready) {
        result.error = "Недостаточно непрерывной внутренней памяти для HTTPS";
      } else if (context.overflow) {
        result.error = "Ответ Filmix превышает допустимый размер";
        result.body.clear();
        result.headers.clear();
      } else if (err != ESP_OK) {
        result.error = "Ошибка HTTPS-запроса";
        result.body.clear();
        result.headers.clear();
      }
      esp_http_client_cleanup(client);
    }
  }
  // The POST body may contain a password; erase the worker's copies before releasing the result.
  erase_secret(request.body);
  erase_secret(request.cookie);
  erase_secret(request.referer);
  {
    std::lock_guard<std::mutex> guard(transport_mutex);
    erase_secret(request_.body);
    erase_secret(request_.cookie);
    erase_secret(request_.referer);
    response_ = std::move(result);
    ready_ = true;
    busy_ = false;
  }
}

bool HttpTransport::run_via_proxy(const HttpRequest &request, HttpResponse &response) {
#if !CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
  response.error = "Для HTTPS-прокси нужен сертификатный bundle"; return false;
#else
  std::string target_host, target_path;
  if (!parse_https_url(request.url, target_host, target_path)) { response.error = "Недопустимый HTTPS-адрес"; return false; }
  int sock = -1;
  if (!connect_socket(proxy_.host, proxy_.port, sock)) {
    response.error = "Прокси: DNS или TCP-подключение не удалось (проверьте адрес, порт и доступность)";
    ESP_LOGE(TAG, "stage=tcp_connect result=failed host=%s port=%u errno=%d",
             proxy_.host.c_str(), static_cast<unsigned>(proxy_.port), errno);
    return false;
  }
  ESP_LOGI(TAG, "stage=tcp_connect result=ok");
  if (proxy_.scheme.rfind("socks",0)==0) {
    if (!socks_tunnel(sock, proxy_, target_host, 443, response.error)) {
      close(sock); ESP_LOGE(TAG, "stage=socks_connect result=failed"); return false;
    }
    ESP_LOGI(TAG, "stage=socks_connect result=ok protocol=%s", proxy_.scheme.c_str());
  } else {
    std::string connect_request = "CONNECT " + target_host + ":443 HTTP/1.1\r\nHost: " + target_host + ":443\r\nConnection: Keep-Alive\r\n";
    connect_request += "\r\n";
    if (!socket_send_all(sock, connect_request)) {
      close(sock); response.error = "HTTP CONNECT: не удалось отправить запрос прокси";
      ESP_LOGE(TAG, "stage=http_connect_send result=failed"); return false;
    }
    std::string proxy_response;
    if (!read_until_headers(sock, proxy_response)) {
      close(sock); response.error = "HTTP CONNECT: прокси не ответил или истёк тайм-аут";
      ESP_LOGE(TAG, "stage=http_connect_response result=timeout_or_invalid"); return false;
    }
    const size_t status_end=proxy_response.find("\r\n"), space=proxy_response.find(' ');
    const int proxy_status = (status_end != std::string::npos && space != std::string::npos && space < status_end)
        ? atoi(proxy_response.substr(space + 1, status_end - space - 1).c_str()) : 0;
    if (proxy_status != 200) {
      close(sock);
      response.error = proxy_status == 407 ? "HTTP CONNECT: прокси требует авторизацию (407)" :
          "HTTP CONNECT: прокси отклонил туннель, код " + std::to_string(proxy_status);
      ESP_LOGE(TAG, "stage=http_connect result=rejected status=%d", proxy_status);
      return false;
    }
    ESP_LOGI(TAG, "stage=http_connect result=ok status=200");
  }

  mbedtls_ssl_context ssl;
  mbedtls_ssl_config conf;
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context ctr_drbg;
  mbedtls_ssl_init(&ssl);
  mbedtls_ssl_config_init(&conf);
  mbedtls_entropy_init(&entropy);
  mbedtls_ctr_drbg_init(&ctr_drbg);
  bool ok = false;
  bool handshake_done = false;
  do {
    const size_t internal_free = heap_caps_get_free_size(TLS_HEAP_CAPS);
    const size_t internal_largest = heap_caps_get_largest_free_block(TLS_HEAP_CAPS);
    ESP_LOGI(TAG, "stage=tls_memory tls_heap_free=%u largest_block=%u caps=0x%04x",
             static_cast<unsigned>(internal_free), static_cast<unsigned>(internal_largest),
             static_cast<unsigned>(TLS_HEAP_CAPS));
    // ESP-IDF/MbedTLS may request a single 128 KiB internal allocation while
    // setting up TLS. If the largest contiguous block is smaller, some builds
    // abort inside the allocator instead of returning an error. Fail safely
    // before entering MbedTLS so a proxy attempt cannot reboot the panel.
    constexpr size_t MIN_TLS_INTERNAL_BLOCK = 160U * 1024U;
    if (internal_largest < MIN_TLS_INTERNAL_BLOCK) {
      response.error = "Недостаточно непрерывной внутренней памяти для TLS через прокси";
      ESP_LOGE(TAG, "stage=tls_setup result=skipped reason=internal_fragmentation largest_block=%u required=%u",
               static_cast<unsigned>(internal_largest),
               static_cast<unsigned>(MIN_TLS_INTERNAL_BLOCK));
      break;
    }
    ESP_LOGI(TAG, "stage=tls_seed result=start");
    int tls_ret = mbedtls_ctr_drbg_seed(&ctr_drbg, mbedtls_entropy_func, &entropy,
                                        reinterpret_cast<const unsigned char *>("filmix-proxy"), 12);
    log_tls_memory("tls_after_seed");
    if (tls_ret != 0) {
      char detail[128] = {};
      mbedtls_strerror(tls_ret, detail, sizeof(detail));
      response.error = "Не удалось инициализировать TLS-генератор случайных чисел";
      ESP_LOGE(TAG, "stage=tls_seed result=failed code=%d detail=%s", tls_ret, detail);
      break;
    }
    ESP_LOGI(TAG, "stage=tls_config_defaults result=start");
    tls_ret = mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                          MBEDTLS_SSL_PRESET_DEFAULT);
    log_tls_memory("tls_after_config_defaults");
    if (tls_ret != 0) {
      char detail[128] = {};
      mbedtls_strerror(tls_ret, detail, sizeof(detail));
      response.error = "Не удалось настроить TLS";
      ESP_LOGE(TAG, "stage=tls_config_defaults result=failed code=%d detail=%s", tls_ret, detail);
      break;
    }
    ESP_LOGI(TAG, "stage=tls_config_defaults result=ok");
    mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &ctr_drbg);
    // Ask the peer to use 4 KiB TLS records. This reduces the contiguous
    // internal-RAM requirement of the TLS input/output buffers on ESP32-P4.
    const int frag_ret = mbedtls_ssl_conf_max_frag_len(&conf, MBEDTLS_SSL_MAX_FRAG_LEN_4096);
    if (frag_ret != 0) {
      response.error = "Не удалось ограничить размер TLS-фрагмента";
      ESP_LOGE(TAG, "stage=tls_config result=failed max_frag_len code=%d", frag_ret);
      break;
    }
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    ESP_LOGI(TAG, "stage=tls_cert_bundle result=start");
    const esp_err_t bundle_ret = esp_crt_bundle_attach(&conf);
    if (bundle_ret != ESP_OK) {
      response.error = "Не удалось подключить сертификатный bundle";
      ESP_LOGE(TAG, "stage=tls_cert_bundle result=failed code=%s", esp_err_to_name(bundle_ret));
      break;
    }
    log_tls_memory("tls_after_cert_bundle");
    // TLS setup can consume substantial internal RAM before the handshake.
    // Re-check the largest block immediately before entering the allocator-heavy stage.
    if (!tls_memory_preflight("proxy_tls_pre_ssl_setup")) {
      response.error = "Недостаточно непрерывной внутренней памяти перед созданием TLS-сессии";
      break;
    }
    ESP_LOGI(TAG, "stage=tls_ssl_setup result=start");
    tls_ret = mbedtls_ssl_setup(&ssl, &conf);
    log_tls_memory("tls_after_ssl_setup");
    if (tls_ret != 0) {
      char detail[128] = {};
      mbedtls_strerror(tls_ret, detail, sizeof(detail));
      response.error = "Не удалось создать TLS-сессию";
      ESP_LOGE(TAG, "stage=tls_ssl_setup result=failed code=%d detail=%s", tls_ret, detail);
      break;
    }
    tls_ret = mbedtls_ssl_set_hostname(&ssl, target_host.c_str());
    if (tls_ret != 0) {
      char detail[128] = {};
      mbedtls_strerror(tls_ret, detail, sizeof(detail));
      response.error = "Не удалось задать имя TLS-сервера";
      ESP_LOGE(TAG, "stage=tls_hostname result=failed code=%d detail=%s", tls_ret, detail);
      break;
    }
    mbedtls_ssl_set_bio(&ssl,&sock,tls_send,tls_recv,nullptr);
    // Certificate parsing and handshake setup may need another large internal block.
    if (!tls_memory_preflight("proxy_tls_pre_handshake")) {
      response.error = "Недостаточно непрерывной внутренней памяти перед TLS handshake";
      break;
    }
    ESP_LOGI(TAG, "stage=tls_handshake result=start");
    log_tls_memory("tls_before_handshake");
    int handshake;
    do { handshake=mbedtls_ssl_handshake(&ssl); } while(handshake==MBEDTLS_ERR_SSL_WANT_READ||handshake==MBEDTLS_ERR_SSL_WANT_WRITE);
    log_tls_memory("tls_after_handshake");
    if (handshake != 0) {
      char detail[128] = {};
      mbedtls_strerror(handshake, detail, sizeof(detail));
      response.error = std::string("TLS Filmix через прокси: ") + detail;
      ESP_LOGE(TAG, "stage=tls_filmix result=failed code=%d detail=%s", handshake, detail);
      break;
    }
    handshake_done = true;
    ESP_LOGI(TAG, "stage=tls_filmix result=ok");
    std::string outgoing=request.method+" "+target_path+" HTTP/1.1\r\nHost: "+target_host+"\r\nConnection: close\r\n";
    if(!request.cookie.empty())outgoing+="Cookie: "+request.cookie+"\r\n";
    if(!request.referer.empty())outgoing+="Referer: "+request.referer+"\r\n";
    if(!request.content_type.empty())outgoing+="Content-Type: "+request.content_type+"\r\n";
    if(!request.origin.empty())outgoing+="Origin: "+request.origin+"\r\n";
    if(!request.user_agent.empty())outgoing+="User-Agent: "+request.user_agent+"\r\n";
    if(!request.accept.empty())outgoing+="Accept: "+request.accept+"\r\n";
    if(!request.x_requested_with.empty())outgoing+="X-Requested-With: "+request.x_requested_with+"\r\n";
    if(request.method=="POST")outgoing+="Content-Length: "+std::to_string(request.body.size())+"\r\n";
    outgoing+="\r\n"+request.body;
    ESP_LOGI(TAG, "stage=tls_write bytes=%u", static_cast<unsigned>(outgoing.size()));
    size_t sent=0;
    while(sent<outgoing.size()){const int n=mbedtls_ssl_write(&ssl,reinterpret_cast<const unsigned char*>(outgoing.data()+sent),outgoing.size()-sent);
      if(n>0)sent+=static_cast<size_t>(n);else if(n!=MBEDTLS_ERR_SSL_WANT_READ&&n!=MBEDTLS_ERR_SSL_WANT_WRITE){
        char detail[128] = {}; mbedtls_strerror(n, detail, sizeof(detail));
        response.error="Не удалось отправить HTTPS-запрос через прокси";
        ESP_LOGE(TAG, "stage=tls_write result=failed code=%d detail=%s sent=%u", n, detail, static_cast<unsigned>(sent));
        break;
      }}
    if (response.error.empty()) ESP_LOGI(TAG, "stage=tls_write result=ok sent=%u", static_cast<unsigned>(sent));
    if(!response.error.empty())break;
    std::string raw; raw.reserve(8192); char buffer[4096];
    ESP_LOGI(TAG, "stage=tls_read result=start");
    while(raw.size()<=MAX_BODY+MAX_HEADER_BYTES){const int n=mbedtls_ssl_read(&ssl,reinterpret_cast<unsigned char*>(buffer),sizeof(buffer));
      if(n>0){if(raw.size()+static_cast<size_t>(n)>MAX_BODY+MAX_HEADER_BYTES){response.error="Ответ Filmix превышает допустимый размер";ESP_LOGE(TAG, "stage=tls_read result=overflow");break;}raw.append(buffer,static_cast<size_t>(n));}
      else if(n==0||n==MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY)break;
      else if(n==MBEDTLS_ERR_SSL_WANT_READ||n==MBEDTLS_ERR_SSL_WANT_WRITE)continue;
      else{char detail[128] = {}; mbedtls_strerror(n, detail, sizeof(detail)); response.error="Ошибка чтения HTTPS через прокси"; ESP_LOGE(TAG, "stage=tls_read result=failed code=%d detail=%s bytes=%u", n, detail, static_cast<unsigned>(raw.size())); break;}}
    ESP_LOGI(TAG, "stage=tls_read result=complete bytes=%u", static_cast<unsigned>(raw.size()));
    if (response.error.empty() && !parse_http_response(raw, response))
      response.error = "HTTP Filmix: некорректный или неполный ответ";
    if (response.error.empty())
      ESP_LOGI(TAG, "stage=filmix_http result=ok status=%d bytes=%u", response.status,
               static_cast<unsigned>(response.body.size()));
    ok=response.error.empty();
  } while(false);
  if (handshake_done) mbedtls_ssl_close_notify(&ssl);
  mbedtls_ssl_free(&ssl);
  mbedtls_ssl_config_free(&conf);
  mbedtls_ctr_drbg_free(&ctr_drbg);
  mbedtls_entropy_free(&entropy);
  close(sock);
  return ok;
#endif
}

}  // namespace filmix

#endif  // USE_ESP32
