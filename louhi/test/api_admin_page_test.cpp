//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The standalone page (dashboard design, "Who may use it"): a configured user
// signs on with a password and holds what a token granted the same would; a
// Lugh token is taken beside a session; the page answers at / and at its own
// addresses, and never in place of an API's error.

#include <gtest/gtest.h>

#include <boost/asio/thread_pool.hpp>
#include <boost/json.hpp>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "dannan/admin/sign_on.h"
#include "dannan/crypto/openssl/adapters.h"
#include "dannan/crypto/openssl/standard.h"
#include "dannan/http/static_site.h"
#include "dannan/storage/file_system.h"
#include "dannan/test/fixtures/sign_on_fakes.h"
#include "dannan/test/fixtures/temp_dir.h"
#include "louhi/api/admin_page.h"
#include "louhi/api/admin_routes.h"
#include "louhi/api/api.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/admin_server.h"
#include "louhi/test/fixtures/fake_driver.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;
namespace json = boost::json;

namespace {

struct AdminPage : test::AdminServer {
  store::MemoryStore store;
  test::FakeDriver images;
  api::Api v1{store, wall, test::node_id(1), images, io.get_executor(), logger};
  const dannan::crypto::openssl::StandardSuite crypto{};
  const dannan::crypto::openssl::EvpHash sha3{dannan::crypto::algorithm::sha3_256};
  const dannan::test::FormHash passwords{};
  boost::asio::thread_pool hashing{1};
  api::AdminUsers users{{user("ops", {"louhi:admin"}), user("web", {"louhi:web:*"}), user("lost", {"lugh:admin"})}};
  dannan::admin::PasswordSignOn sign_on{options(), users, passwords, sha3, crypto.suite().entropy, steady, wall, hashing.get_executor(), logger};
  dannan::admin::FirstOf either{{{sign_on, std::string(dannan::admin::session_prefix)}, {verifier, {}}}};
  api::AdminRoutes routes{store, wall, crypto.suite().hash, io.get_executor(), logger};
  dannan::admin::Api kit{test::admin_options(), either, steady, wall, io.get_executor(), logger};
  dannan::test::TempDir dir;
  dannan::storage::PosixFileSystem disk;
  std::unique_ptr<dannan::http::StaticSite> site;

  AdminPage() {
    std::filesystem::create_directory(dir.path() / "assets");
    std::ofstream(dir.path() / "index.html", std::ios::binary) << "<title>Louhi</title>";
    std::ofstream(dir.path() / "assets" / "page-a1.js", std::ios::binary) << "1;";
    dannan::http::StaticSiteOptions files;
    files.root = dir.path();
    files.immutable_prefix = "/assets/";
    files.spa_fallback = true;
    site = std::make_unique<dannan::http::StaticSite>(std::move(files), disk);
    routes.add(kit);
    sign_on.add_routes(kit);
    start(v1, [this](dannan::http::Router& router) { api::add_admin_page(router, kit, *site); }, &kit);
  }
  ~AdminPage() override {
    stop();
    hashing.join();
  }

  dannan::admin::User user(const std::string& name, std::vector<std::string> scopes) const {
    dannan::admin::User out;
    out.username = name;
    out.subject = name;
    out.stored = passwords.hash(dannan::test::secret_of(name + "-password"), dannan::test::form_cost);
    out.scopes = std::move(scopes);
    return out;
  }
  static dannan::admin::SignOnOptions options() {
    dannan::admin::SignOnOptions out;
    out.unknown_cost = dannan::test::form_cost;
    return out;
  }
  test::Reply sign(const std::string& name, const std::string& password) {
    return send("POST", "/session", "", json::serialize(json::object{{"username", name}, {"password", password}}));
  }
  std::string token_of(const std::string& name) {
    const auto reply = sign(name, name + "-password");
    EXPECT_EQ(reply.status, 200u) << name;
    const json::value token = reply.at("token");
    return token.is_string() ? std::string(token.as_string()) : std::string();
  }
};

}  // namespace

TEST_F(AdminPage, AUserSignsOnWithAPasswordAndTheTokenIsTakenUntilTheySignOut) {
  const auto token = token_of("web");
  ASSERT_FALSE(token.empty());
  EXPECT_EQ(send("GET", "/api/v1/projects", token).status, 200u);
  EXPECT_EQ(send("DELETE", "/session", token).status, 204u);
  EXPECT_EQ(send("GET", "/api/v1/projects", token).status, 401u);
  // Last: after one failure the kit has the address wait before it may try again.
  EXPECT_EQ(sign("ops", "wrong").status, 401u);
}

TEST_F(AdminPage, AUserHoldsWhatATokenGrantedTheSameWould) {
  for (const char* body : {R"({"name":"web"})", R"({"name":"api"})"}) ASSERT_EQ(send("POST", "/api/v1/projects", "admin", body).status, 201u);
  const auto web = token_of("web");
  EXPECT_EQ(send("GET", "/api/v1/projects", web).names(), "web");
  EXPECT_EQ(send("GET", "/api/v1/projects/web", web).status, 200u);
  EXPECT_EQ(send("GET", "/api/v1/projects/api", web).status, 403u);
  EXPECT_EQ(send("GET", "/api/v1/projects", token_of("ops")).names(), "api,web");
  EXPECT_EQ(send("GET", "/api/v1/projects", token_of("lost")).status, 403u) << "another service's scope gives nothing";
}

TEST_F(AdminPage, ATokenOfAnIssuerIsTakenBesideASession) { EXPECT_EQ(send("GET", "/api/v1/projects", "admin").status, 200u); }

TEST_F(AdminPage, ThePageAnswersAtTheRootAndAtItsOwnAddresses) {
  for (const char* path : {"/", "/projects", "/projects/web/definitions/site"}) {
    const auto reply = send("GET", path, "");
    EXPECT_EQ(reply.status, 200u) << path;
    EXPECT_EQ(reply.text, "<title>Louhi</title>") << path;
  }
  const auto script = send("GET", "/assets/page-a1.js", "");
  EXPECT_EQ(script.status, 200u);
  EXPECT_NE(script.header("Cache-Control").find("immutable"), std::string::npos);
  EXPECT_EQ(send("GET", "/assets/none.js", "").status, 404u);
}

TEST_F(AdminPage, ThePageNeverAnswersInPlaceOfAnApisError) {
  const auto admin_path = send("GET", "/api/v1/nope", "admin");
  EXPECT_EQ(admin_path.status, 404u);
  EXPECT_EQ(admin_path.code(), "not_found");
  EXPECT_EQ(send("GET", "/api/v1/projects", "").status, 401u);
  const auto old_path = send("GET", "/v1/nope", "admin");
  EXPECT_EQ(old_path.status, 404u);
  EXPECT_TRUE(old_path.at("error").is_string()) << "the flat error its callers read";
}

TEST(NoIssuer, RefusesEveryToken) {
  const api::NoIssuer none{};
  EXPECT_TRUE(std::holds_alternative<std::string>(none.verify("admin")));
}
