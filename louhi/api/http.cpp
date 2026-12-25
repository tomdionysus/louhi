//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/http.h"

#include <atomic>
#include <boost/json.hpp>
#include <functional>
#include <future>
#include <limits>
#include <stdexcept>

#include "dannan/contract/time_wait.h"
#include "dannan/encoding/percent.h"
#include "dannan/http/server.h"
#include "dannan/listen/listener.h"
#include "louhi/model/records.h"

namespace louhi::api {

namespace {

namespace asio = boost::asio;
namespace http = dannan::http;
using Field = boost::beast::http::field;

// The longest the Api works on one request: each image of a definition
// resolved in turn, and a minute for the write and the answer. Dannan's idle
// deadline runs while it works, so it is never shorter than this.
constexpr std::chrono::milliseconds longest_answer = Api::resolve_deadline * model::max_containers + std::chrono::minutes(1);

http::Response rendered(const Response& response) {
  http::Response out;
  out.status = static_cast<http::Status>(response.status);
  out.headers.set(Field::content_type, "application/json");
  if (response.status == 401) out.headers.set(Field::www_authenticate, "Bearer realm=\"louhi\"");
  out.body = boost::json::serialize(response.body);
  return out;
}

// The error body's code for an answer Dannan's server makes itself.
std::string_view code_of(http::Status status) {
  switch (status) {
    case http::Status::request_timeout:
      return "timed_out";
    case http::Status::payload_too_large:
    case http::Status::request_header_fields_too_large:
      return "too_large";
    case http::Status::service_unavailable:
      return "busy";
    case http::Status::internal_server_error:
      return "internal";
    default:
      return "invalid";
  }
}

std::string decoded(std::string_view text) {
  try {
    return dannan::encoding::percent_decode(text, dannan::encoding::Decoding::strict, dannan::encoding::MalformedEscape::refuse);
  } catch (const std::invalid_argument&) {
    throw Invalid("the query holds a malformed escape");
  }
}

// What a body is read in at most at once.
constexpr size_t body_piece = 64 * 1024;

enum class Read { whole, too_large, failed };

// Reads the body whole, or as far as `limit`, which is Louhi's to answer: the
// core's own 413 has one shape for every path. Nothing is told inline.
void read_up_to(const std::shared_ptr<http::Exchange>& exchange, size_t limit, std::shared_ptr<std::string> body, std::function<void(Read)> done) {
  exchange->read_body(body_piece, [exchange, limit, body, done = std::move(done)](std::optional<std::string> piece, const std::string&) mutable {
    if (!piece) return done(Read::failed);
    if (piece->empty()) return done(Read::whole);
    if (piece->size() > limit - body->size()) return done(Read::too_large);
    body->append(*piece);
    read_up_to(exchange, limit, body, std::move(done));
  });
}

}  // namespace

Target parse_target(std::string_view target) {
  Target out;
  const size_t question = target.find('?');
  out.path = std::string(target.substr(0, question));
  if (question == std::string_view::npos) return out;
  std::string_view rest = target.substr(question + 1);
  while (!rest.empty()) {
    const size_t amp = rest.find('&');
    const auto pair = rest.substr(0, amp);
    if (!pair.empty()) {
      const size_t equals = pair.find('=');
      std::string name = decoded(pair.substr(0, equals));
      std::string value = equals == std::string_view::npos ? "" : decoded(pair.substr(equals + 1));
      if (!out.query.emplace(std::move(name), std::move(value)).second) throw Invalid("the query names a parameter twice");
    }
    if (amp == std::string_view::npos) break;
    rest = rest.substr(amp + 1);
  }
  return out;
}

struct HttpServer::State : std::enable_shared_from_this<HttpServer::State> {
  State(asio::io_context& io_context, Api& a, const Authenticator& auth, const dannan::contract::TimeSource& t, HttpConfig cfg,
        dannan::status::ScopedLogger log, const dannan::admin::Api* kit, std::function<void(http::Router&)> more)
      : io(io_context), api(a), authenticator(auth), time(t), config(std::move(cfg)), logger(std::move(log)), admin(kit), beside(std::move(more)) {}

  void take(std::shared_ptr<http::Exchange> exchange);
  http::Router routes();
  std::unique_ptr<dannan::listen::StreamListener> listen(const std::string& name, const HttpListen& where,
                                                         std::shared_ptr<dannan::listen::Certificates> certificates, dannan::listen::TlsTuning tuning);

  asio::io_context& io;
  Api& api;
  const Authenticator& authenticator;
  const dannan::contract::TimeSource& time;
  const HttpConfig config;
  dannan::status::ScopedLogger logger;
  const dannan::admin::Api* const admin;
  const std::function<void(http::Router&)> beside;
  // Before the server, which goes first.
  std::unique_ptr<dannan::listen::StreamListener> plain;
  std::unique_ptr<dannan::listen::StreamListener> tls;
  std::unique_ptr<http::Server> server;
  std::atomic<uint16_t> port{0};
  std::atomic<uint16_t> tls_port{0};
  // Shared while a request is handed to the Api, so requests go side by side;
  // exclusive to set `stopped`, so none is handed over once stop() has.
  dannan::contract::IoSharedMutex mutex;
  bool stopped DANNAN_GUARDED_BY(mutex) = false;
};

// Signs the request in, reads its body within the read deadline, and hands it
// to the Api. On the connection's strand until the body is asked for.
void HttpServer::State::take(std::shared_ptr<http::Exchange> exchange) {
  const auto& head = exchange->head();
  Request request;
  try {
    Target target = parse_target(std::string_view(head.target().data(), head.target().size()));
    request.path = std::move(target.path);
    request.query = std::move(target.query);
  } catch (const Invalid& error) {
    return exchange->respond(rendered(error_response(400, "invalid", error.what())));
  }
  const auto authorization = head[Field::authorization];
  auto signed_in = authenticator.authenticate(std::string_view(authorization.data(), authorization.size()));
  if (auto* why = std::get_if<std::string>(&signed_in)) return exchange->respond(rendered(error_response(401, "unauthenticated", *why)));
  request.method = std::string(head.method_string());

  // Whichever is first, the body read or the deadline, answers.
  auto settled = std::make_shared<std::atomic<bool>>(false);
  auto late = dannan::contract::TimeWait::start(io.get_executor(), time, time.now() + config.read_timeout, [exchange, settled] {
    if (!settled->exchange(true)) exchange->respond(rendered(error_response(408, "timed_out", "the request body did not arrive in time")));
  });
  const auto body = std::make_shared<std::string>();
  read_up_to(
      exchange, config.maximum_body, body,
      [weak = weak_from_this(), exchange, settled, late, body, grant = std::move(std::get<Grant>(signed_in)), request = std::move(request)](Read read) mutable {
        late->cancel();
        // A read that failed: the connection has gone.
        if (settled->exchange(true) || read == Read::failed) return;
        if (read == Read::too_large) return exchange->respond(rendered(error_response(413, "too_large", "the request body is larger than this takes")));
        request.body = std::move(*body);
        const auto state = weak.lock();
        if (!state) return;
        dannan::contract::ReadLock lock(state->mutex);
        if (state->stopped) return;
        state->api.handle(grant, request, [exchange](Response response) { exchange->respond(rendered(response)); });
      });
}

http::Router HttpServer::State::routes() {
  http::RouteOptions bounds;
  bounds.body_limit = std::numeric_limits<uint64_t>::max();  // take() bounds it
  bounds.idle = config.read_timeout + longest_answer;
  const auto handler = [weak = weak_from_this()](std::shared_ptr<http::Exchange> exchange) {
    if (const auto state = weak.lock()) state->take(std::move(exchange));
  };
  http::Router router;
  if (admin) {
    // Its fallback answers what neither has. The methods no route of the Api
    // takes are given to the Api too, which refuses them in /v1's shape.
    admin->install(router);
    for (const auto method :
         {http::Verb::get, http::Verb::put, http::Verb::post, http::Verb::delete_, http::Verb::patch, http::Verb::head, http::Verb::options})
      router.add(method, "/v1/{path...}", handler, bounds);
    // Last: the page takes every path no route before it has.
    if (beside) beside(router);
    return router;
  }
  for (const auto method : {http::Verb::get, http::Verb::put, http::Verb::post, http::Verb::delete_}) router.add(method, "/{path...}", handler, bounds);
  // The methods no route of the Api takes, which it refuses at once, so the
  // fallback's default bounds do.
  router.fallback([handler](std::shared_ptr<http::Exchange> exchange, bool, const std::vector<http::Verb>&) { handler(std::move(exchange)); });
  return router;
}

std::unique_ptr<dannan::listen::StreamListener> HttpServer::State::listen(const std::string& name, const HttpListen& where,
                                                                          std::shared_ptr<dannan::listen::Certificates> certificates,
                                                                          dannan::listen::TlsTuning tuning) {
  dannan::listen::ListenerConfig settings;
  settings.name = name;
  settings.host = where.host;
  settings.port = where.port;
  settings.certificates = std::move(certificates);
  settings.tls.alpn = {"http/1.1"};
  settings.tls.tuning = std::move(tuning);
  settings.max_connections = config.maximum_connections;
  auto listener = std::make_unique<dannan::listen::StreamListener>(io, std::move(settings), &time);
  server->serve(*listener);
  return listener;
}

HttpServer::HttpServer(asio::io_context& io, Api& api, const Authenticator& authenticator, const dannan::contract::TimeSource& time, HttpConfig config,
                       dannan::status::ScopedLogger logger, const dannan::admin::Api* admin, std::function<void(http::Router&)> beside)
    : _state(std::make_shared<State>(io, api, authenticator, time, std::move(config), std::move(logger), admin, std::move(beside))) {}

HttpServer::~HttpServer() {
  try {
    stop();
  } catch (const std::exception& e) {
    _state->logger.error(std::string("stopping the API: ") + e.what());
  }
}

void HttpServer::start() {
  auto& s = *_state;
  if (!s.config.plain && !s.config.tls) throw std::invalid_argument("the API has neither an HTTP nor an HTTPS listener");
  // Read first, so that nothing listens when they cannot be.
  std::shared_ptr<dannan::listen::Certificates> certificates;
  if (s.config.tls) certificates = std::make_shared<dannan::listen::Certificates>(s.config.tls->certificates);

  http::ServerOptions options;
  options.header_bytes = s.config.maximum_header;
  // A connection has one request in hand, so the listeners' caps are the bound.
  options.in_flight = 2 * s.config.maximum_connections;
  options.head_deadline = s.config.read_timeout;
  options.default_headers.set(Field::cache_control, "no-store");
  options.error_body = [](http::Status status, const std::string& reason) {
    return rendered(error_response(static_cast<unsigned>(status), code_of(status), reason));
  };
  if (s.admin) options.error_body = s.admin->error_body();
  options.time = &s.time;
  s.server = std::make_unique<http::Server>(s.io.get_executor(), std::move(options), s.routes(), nullptr, s.logger);
  if (const auto& plain = s.config.plain) {
    s.plain = s.listen("api-http", *plain, nullptr, {});
    s.port = s.plain->port();
    s.logger.info("HTTP listening on " + plain->host + ":" + std::to_string(s.port.load()));
  }
  if (const auto& tls = s.config.tls) {
    s.tls = s.listen("api-https", *tls, std::move(certificates), tls->tuning);
    s.tls_port = s.tls->port();
    s.logger.info("HTTPS listening on " + tls->host + ":" + std::to_string(s.tls_port.load()));
  }
}

void HttpServer::stop() {
  auto& s = *_state;
  if (!s.server) return;
  {
    dannan::contract::ReadLock lock(s.mutex);
    if (s.stopped) return;
  }
  auto finished = std::make_shared<std::promise<void>>();
  auto future = finished->get_future();
  s.server->stop([finished] { finished->set_value(); });
  const bool clean = future.wait_for(s.config.stop_wait) == std::future_status::ready;
  {
    dannan::contract::WriteLock lock(s.mutex);
    s.stopped = true;
  }
  if (clean) return;
  s.logger.warn("requests in hand were not answered within the stop's bound; closing them");
  for (auto* listener : {s.plain.get(), s.tls.get()})
    if (listener) listener->close_all();
}

uint16_t HttpServer::port() const noexcept { return _state->port.load(); }

uint16_t HttpServer::tls_port() const noexcept { return _state->tls_port.load(); }

}  // namespace louhi::api
