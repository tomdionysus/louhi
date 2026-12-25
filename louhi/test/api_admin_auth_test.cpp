//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Louhi's sign-in behind the admin kit (Tir Admin's docs/admin-api.md,
// "Credentials and scopes"; TODO/ACTIVE.md, the form of the scopes): a project's
// scope opens that project's routes and nothing that shows the nodes, whoami
// answers what is in force, and a credential that names nobody is unresolved.

#include <gtest/gtest.h>

#include <boost/asio/io_context.hpp>
#include <optional>
#include <string>
#include <vector>

#include "dannan/test/fixtures/stepped_time.h"
#include "louhi/api/admin_auth.h"

using namespace louhi;
using Kind = dannan::admin::Verdict::Kind;
using Scopes = std::vector<std::string>;

namespace {

constexpr uint64_t now_unix = 1'800'000'000;

class OneToken final : public api::TokenVerifier {
 public:
  api::Claims claims{"alice", {"louhi"}, {"louhi:web:read"}, now_unix + 300, false};
  std::variant<api::Claims, std::string> verify(std::string_view token) const override {
    if (token == "good") return claims;
    return std::string("not signed by a trusted issuer");
  }
};

Scopes in_force(const Scopes& granted) { return api::scopes_in_force(api::Grant("alice", granted, 0)); }

struct AdminSignin : ::testing::Test {
  dannan::test::SteppedWall wall{now_unix * 1000};
  OneToken tokens;
  api::Authenticator authenticator{tokens, wall};
  api::AdminVerifier verifier{authenticator};
  boost::asio::io_context io;

  dannan::admin::Verdict verdict(const std::string& credential) {
    std::optional<dannan::admin::Verdict> got;
    verifier.verify(credential, io.get_executor(), [&](dannan::admin::Verdict v) { got = std::move(v); });
    EXPECT_FALSE(got.has_value()) << "posted, never called inline";
    io.restart();
    io.run();
    if (!got) {
      ADD_FAILURE() << "no answer";
      return {};
    }
    return *got;
  }
};

}  // namespace

TEST(ScopesInForce, AProjectsScopeOpensProjectsAndNotTheNodes) { EXPECT_EQ(in_force({"louhi:web:read"}), (Scopes{"louhi:projects.read", "louhi:web:read"})); }

TEST(ScopesInForce, AStarIsWrittenOutAsItsActions) {
  EXPECT_EQ(in_force({"louhi:web:*"}), (Scopes{"louhi:projects.read", "louhi:web:read", "louhi:web:register", "louhi:web:run"}));
}

TEST(ScopesInForce, ReadAloneOpensNoProject) { EXPECT_EQ(in_force({"louhi:read"}), (Scopes{"louhi:read"})); }

TEST(ScopesInForce, AdminIsAsGranted) { EXPECT_EQ(in_force({"louhi:admin"}), (Scopes{"louhi:admin"})); }

TEST(ScopesInForce, ATokenCannotNameTheProjectsScopeItself) { EXPECT_EQ(in_force({"louhi:projects.read"}), Scopes{}); }

TEST(ScopesInForce, AnotherServicesScopesAreLeftOut) { EXPECT_EQ(in_force({"openid", "lir:admin", "louhi:read"}), (Scopes{"louhi:read"})); }

TEST_F(AdminSignin, AGoodTokenNamesItsSubjectScopesAndEnd) {
  const auto got = verdict("good");
  ASSERT_EQ(got.kind, Kind::resolved);
  EXPECT_EQ(got.principal.subject, "alice");
  EXPECT_EQ(got.principal.scopes, (Scopes{"louhi:projects.read", "louhi:web:read"}));
  EXPECT_EQ(got.expires_unix_ms, std::optional<uint64_t>((now_unix + 300) * 1000));
}

TEST_F(AdminSignin, ReadAloneResolves) {
  tokens.claims.scopes = {"louhi:read"};
  EXPECT_EQ(verdict("good").kind, Kind::resolved);
}

TEST_F(AdminSignin, ABadTokenIsUnresolvedAndSaysWhy) {
  const auto got = verdict("forged");
  EXPECT_EQ(got.kind, Kind::unresolved);
  EXPECT_EQ(got.why, "not signed by a trusted issuer");
}

// Design, "The endpoints": such a token is refused on every route with 403, not
// 401: it names somebody, who may do nothing here.
TEST_F(AdminSignin, ATokenWithNoScopeOfLouhisNamesSomebodyWithNone) {
  tokens.claims.scopes = {"openid", "lir:admin"};
  const auto got = verdict("good");
  ASSERT_EQ(got.kind, Kind::resolved);
  EXPECT_EQ(got.principal.subject, "alice");
  EXPECT_EQ(got.principal.scopes, Scopes{});
}
