#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  using SocketHandle = SOCKET;
  constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
  inline void close_socket(SocketHandle s) { closesocket(s); }
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <unistd.h>
  using SocketHandle = int;
  constexpr SocketHandle kInvalidSocket = -1;
  inline void close_socket(SocketHandle s) { close(s); }
#endif

namespace rfl {

class LocalAssetServer {
public:
  explicit LocalAssetServer(std::string htmlContent)
      : html_(std::move(htmlContent)) {}

  ~LocalAssetServer() { stop(); }

  bool start() {
#ifdef _WIN32
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
#endif
    listen_sock_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock_ == kInvalidSocket) return false;

    int opt = 1;
    setsockopt(listen_sock_, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0; // Let OS pick a free ephemeral port

    if (bind(listen_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
      close_socket(listen_sock_);
      listen_sock_ = kInvalidSocket;
      return false;
    }

    socklen_t len = sizeof(addr);
    if (getsockname(listen_sock_, reinterpret_cast<sockaddr*>(&addr), &len) != 0) {
      close_socket(listen_sock_);
      listen_sock_ = kInvalidSocket;
      return false;
    }
    port_ = ntohs(addr.sin_port);

    if (listen(listen_sock_, 16) != 0) {
      close_socket(listen_sock_);
      listen_sock_ = kInvalidSocket;
      return false;
    }

    running_.store(true);
    worker_ = std::thread([this]() { serveLoop(); });
    return true;
  }

  void stop() {
    if (!running_.exchange(false)) return;
    if (listen_sock_ != kInvalidSocket) {
      close_socket(listen_sock_);
      listen_sock_ = kInvalidSocket;
    }
    if (worker_.joinable()) worker_.join();
#ifdef _WIN32
    WSACleanup();
#endif
  }

  uint16_t port() const { return port_; }
  std::string url() const {
    return "http://127.0.0.1:" + std::to_string(port_) + "/";
  }

private:
  void serveLoop() {
    while (running_.load()) {
      sockaddr_in clientAddr{};
      socklen_t clientLen = sizeof(clientAddr);
      SocketHandle client =
          accept(listen_sock_, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
      if (client == kInvalidSocket) break;

      char reqBuf[2048];
      int n = static_cast<int>(recv(client, reqBuf, sizeof(reqBuf) - 1, 0));
      if (n > 0) {
        reqBuf[n] = '\0';
        std::string req(reqBuf, static_cast<size_t>(n));
        if (req.find("GET /favicon.ico") == 0) {
          const std::string resp =
              "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
          sendAll(client, resp.data(), resp.size());
        } else {
          std::ostringstream hdr;
          hdr << "HTTP/1.1 200 OK\r\n"
              << "Content-Type: text/html; charset=utf-8\r\n"
              << "Content-Length: " << html_.size() << "\r\n"
              << "Cache-Control: no-cache\r\n"
              << "Connection: close\r\n\r\n";
          std::string h = hdr.str();
          sendAll(client, h.data(), h.size());
          sendAll(client, html_.data(), html_.size());
        }
      }
      close_socket(client);
    }
  }

  static void sendAll(SocketHandle s, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
      int k = static_cast<int>(send(s, data + sent, static_cast<int>(len - sent), 0));
      if (k <= 0) break;
      sent += static_cast<size_t>(k);
    }
  }

  std::string html_;
  SocketHandle listen_sock_ = kInvalidSocket;
  uint16_t port_ = 0;
  std::atomic<bool> running_{false};
  std::thread worker_;
};

} // namespace rfl
