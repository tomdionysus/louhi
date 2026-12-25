//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <gtest/gtest.h>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>
#include <boost/json.hpp>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>

#include "dannan/admin/api.h"
#include "dannan/contract/time_source.h"
#include "dannan/status/log.h"
#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/api/admin_auth.h"
#include "louhi/api/http.h"

// Louhi's HTTP server with the admin kit on it, on a loopback port, and a client
// that sends one request to it. What the routes are over is the test's own.
namespace louhi::test {

namespace asio = boost::asio;
namespace json = boost::json;
using tcp = asio::ip::tcp;

// Tokens by name: the scopes a test signs in with.
class NamedTokens final : public api::TokenVerifier {
 public:
  std::variant<api::Claims, std::string> verify(std::string_view token) const override {
    if (token == "admin") return api::Claims{"root", {"louhi"}, {"louhi:admin"}, 4'000'000'000, false};
    if (token == "reader") return api::Claims{"bob", {"louhi"}, {"louhi:web:read"}, 4'000'000'000, false};
    if (token == "runner") return api::Claims{"run", {"louhi"}, {"louhi:web:run"}, 4'000'000'000, false};
    if (token == "maker") return api::Claims{"mak", {"louhi"}, {"louhi:web:register"}, 4'000'000'000, false};
    if (token == "nodes") return api::Claims{"ops", {"louhi"}, {"louhi:read"}, 4'000'000'000, false};
    return std::string("not a token this test knows");
  }
};

// One answer, read off the wire.
struct Reply {
  unsigned status = 0;
  std::string head;
  std::string text;
  json::value body;

  std::string header(const std::string& name) const {
    const auto at = head.find("\r\n" + name + ": ");
    if (at == std::string::npos) return {};
    const auto from = at + name.size() + 4;
    return head.substr(from, head.find("\r\n", from) - from);
  }
  std::string code() const {
    const auto* outer = body.if_object();
    const auto* error = outer ? outer->if_contains("error") : nullptr;
    const auto* inner = error ? error->if_object() : nullptr;
    const auto* named = inner ? inner->if_contains("code") : nullptr;
    return named && named->is_string() ? std::string(named->as_string()) : std::string();
  }
  json::value at(const std::string& name) const {
    const auto* object = body.if_object();
    const auto* member = object ? object->if_contains(name) : nullptr;
    return member ? *member : json::value();
  }
  // The names of a list's items, in the order answered.
  std::string names() const {
    std::string out;
    const json::value items = at("items");
    if (!items.is_array()) return "no items";
    for (const auto& item : items.as_array()) out += (out.empty() ? "" : ",") + std::string(item.at("name").as_string());
    return out;
  }
};

inline dannan::admin::ApiOptions admin_options() {
  dannan::admin::ApiOptions out;
  out.service = "louhi";
  out.version = "0";
  out.cors_origins = {"https://console.example"};
  return out;
}

// A test's fixture derives from this, adds its routes to `admin`, then calls
// start() in its constructor and stop() in its destructor, while its routes and
// its Api are still there.
struct AdminServer : ::testing::Test {
  asio::io_context io;
  asio::executor_work_guard<asio::io_context::executor_type> work = asio::make_work_guard(io);
  dannan::test::SteppedWall wall;
  const dannan::contract::SteadyTimeSource steady;
  dannan::status::ScopedLogger logger{std::make_shared<dannan::status::NullSink>(), "test"};
  NamedTokens tokens;
  api::Authenticator authenticator{tokens, wall};
  api::AdminVerifier verifier{authenticator};
  dannan::admin::Api admin{admin_options(), verifier, steady, wall, io.get_executor(), logger};
  std::unique_ptr<api::HttpServer> server;
  std::thread runner;

  // `kit` is a test's own admin Api, in place of `admin`.
  void start(api::Api& v1, std::function<void(dannan::http::Router&)> beside = {}, const dannan::admin::Api* kit = nullptr) {
    runner = std::thread([this] { io.run(); });
    api::HttpConfig config;
    config.plain = api::HttpListen{"127.0.0.1", 0};
    config.maximum_body = 1024;
    server = std::make_unique<api::HttpServer>(io, v1, authenticator, steady, config, logger, kit ? kit : &admin, std::move(beside));
    server->start();
  }
  void stop() {
    server->stop();
    server.reset();
    work.reset();
    io.stop();
    runner.join();
  }

  Reply send(const std::string& method, const std::string& path, const std::string& token, const std::string& body = "", const std::string& if_match = "",
             const std::string& origin = "") {
    std::string request = method + " " + path + " HTTP/1.1\r\nHost: louhi\r\nConnection: close\r\n";
    if (!token.empty()) request += "Authorization: Bearer " + token + "\r\n";
    if (!if_match.empty()) request += "If-Match: " + if_match + "\r\n";
    if (!origin.empty()) request += "Origin: " + origin + "\r\n";
    if (method == "OPTIONS") request += "Access-Control-Request-Method: GET\r\n";
    if (!body.empty()) request += "Content-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
    request += "\r\n" + body;
    asio::io_context client;
    tcp::socket socket(client);
    socket.connect(tcp::endpoint(asio::ip::make_address("127.0.0.1"), server->port()));
    asio::write(socket, asio::buffer(request));
    std::string raw;
    boost::system::error_code ec;
    asio::read(socket, asio::dynamic_buffer(raw), ec);
    Reply out;
    const auto end = raw.find("\r\n\r\n");
    if (raw.size() < 12 || end == std::string::npos) return out;
    out.status = static_cast<unsigned>(std::stoi(raw.substr(9, 3)));
    out.head = raw.substr(0, end + 2);
    out.text = raw.substr(end + 4);
    if (!out.text.empty()) out.body = json::parse(out.text, ec);
    return out;
  }
};

}  // namespace louhi::test
