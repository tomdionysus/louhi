//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/model/settle.h"

#include <algorithm>
#include <cstdint>
#include <tuple>

namespace louhi::model {
namespace {

// The versions' one value but for the time in `at`, with that time as `pick`
// chooses it from all of them; none if anything else differs.
template <class T, class Pick>
std::optional<T> alike_but_for(const std::vector<T>& versions, uint64_t T::* at, Pick pick) {
  if (versions.empty()) return std::nullopt;
  auto kept = versions.front();
  for (auto version : versions) {
    const auto time = pick(kept.*at, version.*at);
    kept.*at = time;
    version.*at = time;
    if (!(version == kept)) return std::nullopt;
  }
  return kept;
}

}  // namespace

std::optional<Project> settle(const std::vector<Project>& versions) {
  return alike_but_for(versions, &Project::created_unix_ms, [](uint64_t a, uint64_t b) { return std::min(a, b); });
}

std::optional<Quota> settle(const std::vector<Quota>& versions) {
  return alike_but_for(versions, &Quota::updated_unix_ms, [](uint64_t a, uint64_t b) { return std::max(a, b); });
}

std::optional<TaskStop> settle(const std::vector<TaskStop>& versions) {
  if (versions.empty()) return std::nullopt;
  const auto& first = versions.front();
  const auto same_task = [&first](const TaskStop& stop) { return stop.task == first.task && stop.project == first.project; };
  if (!std::all_of(versions.begin(), versions.end(), same_task)) return std::nullopt;
  const auto order = [](const TaskStop& stop) { return std::tie(stop.requested_unix_ms, stop.requested_by, stop.reason); };
  return *std::min_element(versions.begin(), versions.end(), [&order](const TaskStop& a, const TaskStop& b) { return order(a) < order(b); });
}

}  // namespace louhi::model
