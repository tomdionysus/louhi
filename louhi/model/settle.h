//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <optional>
#include <vector>

#include "louhi/model/records.h"

// What Louhi settles by itself when nodes that had not seen each other's write
// left several versions of one record (TODO/2026-12-24-settling-records.md): only
// versions that mean the same (the maintainer, 2026-12-24). Given every version
// of one key, each returns the one to keep, or none when a person must choose;
// none for no versions, or for versions of different records.
//
// The answer is the same whatever order the versions come in, so nodes that
// settle one key at once write the same bytes.
namespace louhi::model {

// Alike but for when they were created: the earliest.
std::optional<Project> settle(const std::vector<Project>& versions);
// Alike but for when they were updated: the latest.
std::optional<Quota> settle(const std::vector<Quota>& versions);
// Every version says stop: the earliest asked, then by who asked and why.
std::optional<TaskStop> settle(const std::vector<TaskStop>& versions);

}  // namespace louhi::model
