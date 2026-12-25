//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// What Louhi says on the routes every service answers alike, as the admin
// contract has them (Tir Admin's docs/admin-api.md).

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "louhi/api/admin_node.h"
#include "louhi/test/fixtures/records.h"

namespace louhi::test {

namespace {

namespace admin = dannan::admin;
using dannan::status::CheckState;
using dannan::status::Health;

CheckState check(const std::string& name, Health health, const std::string& reason = "") {
  CheckState out;
  out.name = name;
  out.health = health;
  out.reason = reason;
  return out;
}

admin::DannanMember member(const model::NodeId& id, const std::string& state) {
  admin::DannanMember out;
  out.id = dannan::identity::to_string(id);
  out.state = state;
  return out;
}

std::string state_of(const std::string& dannan_state) {
  const auto found = api::admin_cluster({member(node_id(1), dannan_state)}, {}, {});
  return found.size() == 1 ? found[0].state : "no member";
}

}  // namespace

TEST(AdminNode, ANodeThatServesIsReadyShortOfSomethingOrNot) {
  const auto whole = api::admin_readiness(Health::ready, {check("louhi.store", Health::ready)});
  EXPECT_TRUE(whole.ready);
  EXPECT_EQ(whole.why, "");
  EXPECT_TRUE(api::admin_readiness(Health::degraded, {check("louhi.store", Health::degraded, "not whole")}).ready);
}

TEST(AdminNode, ANodeNotReadyNamesTheChecksAndNeverTheirReasons) {
  const auto answer =
      api::admin_readiness(Health::not_ready, {check("dannan.clock", Health::ready), check("louhi.runtime", Health::not_ready, "no answer on /run/secret.sock"),
                                               check("louhi.store", Health::degraded, "not whole")});
  EXPECT_FALSE(answer.ready);
  EXPECT_NE(answer.why.find("louhi.runtime"), std::string::npos) << answer.why;
  EXPECT_EQ(answer.why.find("secret"), std::string::npos) << answer.why;
  EXPECT_EQ(answer.why.find("dannan.clock"), std::string::npos) << answer.why;
  EXPECT_EQ(answer.why.find("louhi.store"), std::string::npos) << answer.why;
}

TEST(AdminNode, ANodeDrainingOrNotYetStartedSaysSo) {
  const auto draining = api::admin_readiness(Health::draining, {check("dannan.drain", Health::draining, "the operator's word")});
  EXPECT_FALSE(draining.ready);
  EXPECT_NE(draining.why.find("draining"), std::string::npos) << draining.why;
  // Startup not complete is no check's.
  const auto starting = api::admin_readiness(Health::not_ready, {});
  EXPECT_FALSE(starting.ready);
  EXPECT_NE(starting.why, "");
}

TEST(AdminNode, TheChecksCarryTheirReasons) {
  const auto found = api::admin_checks({check("louhi.runtime", Health::ready), check("louhi.store", Health::degraded, "not whole")});
  ASSERT_EQ(found.size(), 2u);
  EXPECT_EQ(found[0].name, "louhi.runtime");
  EXPECT_TRUE(found[0].ok);
  EXPECT_FALSE(found[0].detail.has_value());
  EXPECT_FALSE(found[1].ok);
  EXPECT_EQ(found[1].detail.value_or(""), "degraded: not whole");
}

TEST(AdminNode, AMembersStateIsTheContractsWord) {
  EXPECT_EQ(state_of("present"), "up");
  EXPECT_EQ(state_of("draining"), "leaving");
  EXPECT_EQ(state_of("silent"), "down");
  EXPECT_EQ(state_of("departed"), "down");
}

TEST(AdminNode, AMemberHasItsAddressAndVersionWhereTheyAreKnown) {
  dannan::membership::NodeRecord record;
  record.id = node_id(1);
  record.host = "192.0.2.1";
  record.port = 7437;
  dannan::membership::NodeRecord six;
  six.id = node_id(2);
  six.host = "2001:db8::2";
  six.port = 7437;
  model::NodeStatus report;
  report.node = node_id(1);
  report.louhi_version = "0.4.0";
  const auto found = api::admin_cluster({member(node_id(1), "present"), member(node_id(2), "present"), member(node_id(3), "silent")}, {six, record}, {report});
  ASSERT_EQ(found.size(), 3u);
  EXPECT_EQ(found[0].id, dannan::identity::to_string(node_id(1)));
  EXPECT_EQ(found[0].address, "192.0.2.1:7437");
  EXPECT_EQ(found[0].version, "0.4.0");
  EXPECT_EQ(found[1].address, "[2001:db8::2]:7437");
  EXPECT_EQ(found[1].version, "");
  EXPECT_EQ(found[2].address, "");
}

TEST(AdminNode, TheManifestIsServedAsItsBuildWroteIt) {
  const auto found = api::admin_manifest(R"({"contract":1,"version":"0.4.0","entry":"/assets/plugin-a1.js","later":true})", "/assets/", "");
  ASSERT_TRUE(found.contains("entry"));
  EXPECT_EQ(found.at("entry"), "/assets/plugin-a1.js");
  EXPECT_TRUE(found.contains("later"));
}

TEST(AdminNode, TheManifestSaysWhereAPasswordSignsOnAsTheNodeKnowsIt) {
  const char* text = R"({"contract":1,"version":"0.4.0","entry":"/assets/p.js","password":"/other"})";
  const auto with = api::admin_manifest(text, "/assets/", "/session");
  ASSERT_TRUE(with.contains("password"));
  EXPECT_EQ(with.at("password"), "/session");
  EXPECT_FALSE(api::admin_manifest(text, "/assets/", "").contains("password"));
}

TEST(AdminNode, AManifestTheConsoleCouldNotUseIsRefused) {
  for (const char* text :
       {"", "[]", "{", R"({"version":"1","entry":"/assets/p.js"})", R"({"contract":2,"version":"1","entry":"/assets/p.js"})",
        R"({"contract":1,"version":"","entry":"/assets/p.js"})", R"({"contract":1,"entry":"/assets/p.js"})", R"({"contract":1,"version":"1"})",
        R"({"contract":1,"version":"1","entry":"/other/p.js"})", R"({"contract":1,"version":"1","entry":"/assets/"})",
        R"({"contract":1,"version":"1","entry":"/assets/../p.js"})", R"({"contract":1,"version":"1","entry":"https://elsewhere/assets/p.js"})"})
    EXPECT_THROW(api::admin_manifest(text, "/assets/", ""), std::invalid_argument) << text;
}

}  // namespace louhi::test
