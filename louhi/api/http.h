//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <boost/asio/io_context.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "dannan/admin/api.h"
#include "dannan/contract/time_source.h"
#include "dannan/http/server.h"
#include "dannan/listen/certificates.h"
#include "dannan/status/log.h"
#include "louhi/api/api.h"
#include "louhi/api/auth.h"
#include "louhi/api/json.h"

// The API over HTTP/1.1 (design, "API and sign-on"), on Dannan's HTTP server:
// plain HTTP, and HTTPS on its own port, each the operator's choice (the
// maintainer, 2026-11-15). Every request, whatever its path and method, is
// signed in from its Authorization header before its body is read, then read
// whole within the body limit and the read deadline and answered by the Api,
// whose route table says what its path is. What Dannan's server answers itself
// (a malformed, late or over-long request) has the Api's error body.
//
// With the admin kit's Api, its routes (/api/v1 and what every service answers)
// are served beside /v1, which keeps its paths and its flat errors. A path
// neither has, and a head that cannot be read, which has no path yet, then have
// the kit's nested error.
namespace louhi::api {

struct HttpListen {
  std::string host = "0.0.0.0";
  // Zero: any; the server's port() says which.
  uint16_t port = 0;
};

struct HttpsListen : HttpListen {
  dannan::listen::CertificatePaths certificates;
  // The TLS lists offered: the root's choice, its Suite's and whatever
  // classical it admits under a Relaxation. Without groups or signature
  // algorithms nothing is served.
  dannan::listen::TlsTuning tuning;
};

struct HttpConfig {
  // Each optional; at least one.
  std::optional<HttpListen> plain;
  std::optional<HttpsListen> tls;
  size_t maximum_body = max_body;
  size_t maximum_header = 16 * 1024;
  // A head not read whole within this is answered 408, and then a body.
  std::chrono::milliseconds read_timeout{30000};
  // How long stop() lets the requests in hand finish before it closes them.
  std::chrono::milliseconds stop_wait{5000};
  // At most this many connections open at once on each listener.
  size_t maximum_connections = 256;
};

// The path and its query, the query's names and values %XX-decoded (Dannan's
// strict decoder: '+' stays '+'). Throws Invalid for a malformed escape or a
// name given twice.
struct Target {
  std::string path;
  std::map<std::string, std::string> query;
};
Target parse_target(std::string_view target);

class HttpServer {
 public:
  // The Api, the authenticator and `time`, which every deadline is kept on,
  // outlive the server and the io context's last work; so does `admin`, every
  // route added to it, when given. `beside` puts what the kit serves on the
  // router itself (the plugin's module) beside its routes, once, at start.
  HttpServer(boost::asio::io_context& io, Api& api, const Authenticator& authenticator, const dannan::contract::TimeSource& time, HttpConfig config,
             dannan::status::ScopedLogger logger, const dannan::admin::Api* admin = nullptr, std::function<void(dannan::http::Router&)> beside = {});
  ~HttpServer();
  HttpServer(const HttpServer&) = delete;
  HttpServer& operator=(const HttpServer&) = delete;

  // Binds and listens. Throws std::invalid_argument for no listener,
  // std::system_error when it cannot bind, std::runtime_error for certificates
  // it cannot load.
  void start();
  // Stops accepting, waits at most stop_wait (real time) for the requests in
  // hand to be answered, and closes what is left unanswered. No request
  // reaches the Api after it returns. Never from an io thread.
  void stop();
  uint16_t port() const noexcept;
  // Zero without HTTPS.
  uint16_t tls_port() const noexcept;

 private:
  struct State;
  std::shared_ptr<State> _state;
};

}  // namespace louhi::api
