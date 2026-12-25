//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <string_view>
#include <vector>

#include "dannan/admin/common.h"
#include "dannan/admin/dannan_routes.h"
#include "dannan/json/json.h"
#include "dannan/membership/node_record.h"
#include "dannan/status/readiness.h"
#include "louhi/model/records.h"

// What Louhi says on the routes every service answers alike (Tir Admin's
// docs/admin-api.md, "What every service answers"), which Dannan's admin kit
// serves. Pure: the root reads the node and hands over what it read.
namespace louhi::api {

// /ready's answer. A degraded node takes work; a draining one does not. The
// route takes no credential, so the sentence names the checks and never their
// reasons, which may hold a path.
dannan::admin::Readiness admin_readiness(dannan::status::Health health, const std::vector<dannan::status::CheckState>& checks);

// The checks of /api/v1/node, for a caller with louhi:read: each with its
// reason, ok only when it is ready.
std::vector<dannan::admin::Check> admin_checks(const std::vector<dannan::status::CheckState>& checks);

// The members of /api/v1/cluster: the agreed roster, each member's address from
// `records` and its version from what it last reported, empty where not known.
std::vector<dannan::admin::ClusterMember> admin_cluster(const std::vector<dannan::admin::DannanMember>& members,
                                                        const std::vector<dannan::membership::NodeRecord>& records,
                                                        const std::vector<model::NodeStatus>& reports);

// The console plugin's manifest, from the text its build wrote.
// Throws std::invalid_argument, saying why, unless it is contract 1 with a
// version and an entry that is a file straight under `module_prefix`. `password`
// is where a password signs on, or empty for nowhere: the node knows, not the
// build, so what the text says of it is left out.
dannan::json::object admin_manifest(std::string_view text, std::string_view module_prefix, std::string_view password);

}  // namespace louhi::api
