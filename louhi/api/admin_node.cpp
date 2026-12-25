//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_node.h"

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace louhi::api {

namespace admin = dannan::admin;
namespace json = dannan::json;
namespace status = dannan::status;

namespace {

// A manifest is three short fields.
constexpr size_t max_manifest = 16 * 1024;

std::string address_of(const dannan::membership::NodeRecord& record) {
  if (record.host.empty()) return {};
  const bool six = record.host.find(':') != std::string::npos;
  return (six ? "[" + record.host + "]" : record.host) + ":" + std::to_string(record.port);
}

std::string state_of(const std::string& dannan_state) {
  if (dannan_state == "present") return "up";
  if (dannan_state == "draining") return "leaving";
  return "down";
}

// A field the console needs: text, and some of it.
std::string text_of(const json::object& manifest, const char* name) {
  const auto* found = manifest.if_contains(name);
  if (!found || !found->is_string() || found->as_string().empty()) throw std::invalid_argument(std::string("the manifest has no ") + name);
  return std::string(found->as_string());
}

}  // namespace

admin::Readiness admin_readiness(status::Health health, const std::vector<status::CheckState>& checks) {
  if (health == status::Health::ready || health == status::Health::degraded) return {true, {}};
  if (health == status::Health::draining) return {false, "the node is draining"};
  std::string named;
  for (const auto& check : checks)
    if (check.health == status::Health::not_ready) named += (named.empty() ? "" : ", ") + check.name;
  if (named.empty()) return {false, "the node has not finished starting"};
  return {false, "not ready: " + named};
}

std::vector<admin::Check> admin_checks(const std::vector<status::CheckState>& checks) {
  std::vector<admin::Check> out;
  out.reserve(checks.size());
  for (const auto& check : checks) {
    admin::Check& row = out.emplace_back();
    row.name = check.name;
    row.ok = check.health == status::Health::ready;
    if (row.ok) continue;
    row.detail = std::string(status::health_name(check.health)) + (check.reason.empty() ? "" : ": " + check.reason);
  }
  return out;
}

std::vector<admin::ClusterMember> admin_cluster(const std::vector<admin::DannanMember>& members, const std::vector<dannan::membership::NodeRecord>& records,
                                                const std::vector<model::NodeStatus>& reports) {
  std::map<std::string, std::string> addresses;
  for (const auto& record : records) addresses.emplace(dannan::identity::to_string(record.id), address_of(record));
  std::map<std::string, std::string> versions;
  for (const auto& report : reports) versions.emplace(dannan::identity::to_string(report.node), report.louhi_version);
  const auto known = [](const std::map<std::string, std::string>& in, const std::string& id) {
    const auto found = in.find(id);
    return found == in.end() ? std::string() : found->second;
  };
  std::vector<admin::ClusterMember> out;
  out.reserve(members.size());
  for (const auto& member : members) out.push_back({member.id, known(addresses, member.id), state_of(member.state), known(versions, member.id)});
  return out;
}

json::object admin_manifest(std::string_view text, std::string_view module_prefix, std::string_view password) {
  if (text.size() > max_manifest) throw std::invalid_argument("the manifest is over 16 KiB");
  std::string why;
  auto parsed = json::parse(text, &why);
  if (!parsed) throw std::invalid_argument("the manifest is not JSON: " + why);
  if (!parsed->is_object()) throw std::invalid_argument("the manifest is not a JSON object");
  auto& manifest = parsed->as_object();
  const auto* contract = manifest.if_contains("contract");
  if (!contract || !contract->is_int64() || contract->as_int64() != 1) throw std::invalid_argument("the manifest is not of contract 1");
  text_of(manifest, "version");
  const auto entry = text_of(manifest, "entry");
  if (!entry.starts_with(module_prefix) || entry.size() == module_prefix.size() || entry.find('/', module_prefix.size()) != std::string::npos)
    throw std::invalid_argument("the manifest's entry is not a file in " + std::string(module_prefix));
  manifest.erase("password");
  if (!password.empty()) manifest["password"] = json::string(password);
  return std::move(manifest);
}

}  // namespace louhi::api
