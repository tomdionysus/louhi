//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The routes every service answers alike (Tir Admin's docs/admin-api.md, "What
// every service answers") and the console plugin's module, on Louhi's own HTTP
// server with what Louhi says on them (api/admin_node.h).

#include <gtest/gtest.h>

#include <boost/json.hpp>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include "dannan/admin/common.h"
#include "dannan/http/static_site.h"
#include "dannan/storage/file_system.h"
#include "dannan/test/fixtures/temp_dir.h"
#include "louhi/api/admin_node.h"
#include "louhi/api/api.h"
#include "louhi/store/memory_store.h"
#include "louhi/test/fixtures/admin_server.h"
#include "louhi/test/fixtures/fake_driver.h"
#include "louhi/test/fixtures/records.h"

using namespace louhi;
namespace json = boost::json;
using dannan::status::CheckState;
using dannan::status::Health;

namespace {

const std::string console = "https://console.example";

struct AdminCommon : test::AdminServer {
  store::MemoryStore store;
  test::FakeDriver images;
  const model::NodeId self = test::node_id(1);
  api::Api v1{store, wall, self, images, io.get_executor(), logger};
  dannan::test::TempDir dir;
  dannan::storage::PosixFileSystem disk;
  std::unique_ptr<dannan::http::StaticSite> module;
  std::mutex mutex;
  Health health = Health::ready;
  std::vector<CheckState> checks;
  const dannan::admin::ListSpec<dannan::admin::ClusterMember> spec = dannan::admin::cluster_spec();
  dannan::admin::VectorSource<dannan::admin::ClusterMember> members{spec, [this] { return roster(); }};
  std::unique_ptr<dannan::admin::Common> common;

  AdminCommon() {
    std::ofstream(dir.path() / "plugin-a1.js", std::ios::binary) << "export default 1;";
    dannan::http::StaticSiteOptions site;
    site.root = dir.path();
    site.immutable_prefix = "/";
    module = std::make_unique<dannan::http::StaticSite>(std::move(site), disk);
    dannan::admin::CommonOptions options;
    options.cluster_id = "louhi";
    options.node_id = dannan::identity::to_string(self);
    options.version = "0.4.0";
    options.module_prefix = "/assets/";
    options.manifest = api::admin_manifest(R"({"contract":1,"version":"0.4.0","entry":"/assets/plugin-a1.js"})", options.module_prefix, "");
    common = std::make_unique<dannan::admin::Common>(
        std::move(options), admin, steady,
        [this] {
          std::lock_guard lock(mutex);
          return api::admin_readiness(health, checks);
        },
        [this] {
          std::lock_guard lock(mutex);
          return api::admin_checks(checks);
        },
        members, module.get());
    start(v1, [this](dannan::http::Router& router) { common->install(router); });
  }
  ~AdminCommon() override { stop(); }

  std::vector<dannan::admin::ClusterMember> roster() const {
    dannan::admin::DannanMember member;
    member.id = dannan::identity::to_string(self);
    member.state = "present";
    dannan::membership::NodeRecord record;
    record.id = self;
    record.host = "192.0.2.1";
    record.port = 7437;
    auto report = test::node_status();
    report.node = self;
    report.louhi_version = "0.4.0";
    return api::admin_cluster({member}, {record}, {report});
  }
  void say(Health now, std::vector<CheckState> why) {
    std::lock_guard lock(mutex);
    health = now;
    checks = std::move(why);
  }
};

CheckState failing(const std::string& name, const std::string& reason) {
  CheckState out;
  out.name = name;
  out.health = Health::not_ready;
  out.reason = reason;
  return out;
}

}  // namespace

TEST_F(AdminCommon, HealthAndReadinessNeedNoCredentialAndTheReasonStaysBehindOne) {
  EXPECT_EQ(send("GET", "/health", "").status, 200u);
  EXPECT_EQ(send("GET", "/ready", "").status, 200u);
  say(Health::not_ready, {failing("louhi.runtime", "no answer on /run/secret.sock")});
  EXPECT_EQ(send("GET", "/health", "").status, 200u);
  const auto open = send("GET", "/ready", "");
  EXPECT_EQ(open.status, 503u);
  EXPECT_EQ(open.at("why"), "not ready: louhi.runtime");
  EXPECT_EQ(send("GET", "/api/v1/node", "").status, 401u);
  const auto node = send("GET", "/api/v1/node", "nodes");
  ASSERT_EQ(node.status, 200u);
  const json::value found = node.at("checks");
  ASSERT_TRUE(found.is_array());
  ASSERT_EQ(found.as_array().size(), 1u);
  EXPECT_EQ(found.as_array()[0].at("detail"), "not_ready: no answer on /run/secret.sock");
}

TEST_F(AdminCommon, TheManifestNamesAModuleTheServerServesToTheConsole) {
  const auto manifest = send("GET", "/.well-known/tir-admin.json", "", "", "", console);
  ASSERT_EQ(manifest.status, 200u);
  EXPECT_EQ(manifest.header("Cache-Control"), "no-cache");
  EXPECT_EQ(manifest.header("Access-Control-Allow-Origin"), console);
  const json::value entry = manifest.at("entry");
  ASSERT_TRUE(entry.is_string());
  const auto module_file = send("GET", std::string(entry.as_string()), "", "", "", console);
  EXPECT_EQ(module_file.status, 200u);
  EXPECT_NE(module_file.header("Content-Type").find("javascript"), std::string::npos);
  EXPECT_NE(module_file.header("Cache-Control").find("immutable"), std::string::npos);
  EXPECT_EQ(module_file.header("Access-Control-Allow-Origin"), console);
}

TEST_F(AdminCommon, TheConsolesOriginIsAnsweredOnAnErrorTooAndAnotherIsNot) {
  const auto refused = send("GET", "/api/v1/node", "", "", "", console);
  EXPECT_EQ(refused.status, 401u);
  EXPECT_EQ(refused.header("Access-Control-Allow-Origin"), console);
  EXPECT_EQ(send("GET", "/api/v1/whoami", "nodes", "", "", "https://other.example").header("Access-Control-Allow-Origin"), "");
  const auto preflight = send("OPTIONS", "/api/v1/whoami", "", "", "", console);
  EXPECT_LT(preflight.status, 300u);
  EXPECT_EQ(preflight.header("Access-Control-Allow-Origin"), console);
}

TEST_F(AdminCommon, WhoamiAndTheClusterAreReadWithLouhiRead) {
  const auto who = send("GET", "/api/v1/whoami", "nodes");
  ASSERT_EQ(who.status, 200u);
  EXPECT_EQ(who.at("subject"), "ops");
  const auto cluster = send("GET", "/api/v1/cluster", "nodes");
  ASSERT_EQ(cluster.status, 200u);
  const json::value items = cluster.at("items");
  ASSERT_TRUE(items.is_array());
  ASSERT_EQ(items.as_array().size(), 1u);
  EXPECT_EQ(items.as_array()[0].at("address"), "192.0.2.1:7437");
  EXPECT_EQ(items.as_array()[0].at("state"), "up");
  EXPECT_EQ(items.as_array()[0].at("version"), "0.4.0");
  EXPECT_EQ(send("GET", "/api/v1/cluster", "reader").status, 403u);
}
