//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/store/replace.h"

#include <utility>
#include <vector>

namespace louhi::store {

void replace(Store& store, const std::string& key, Bytes value, Deadline deadline, Executor executor, Completion<Done> done) {
  const auto held = store.versions(key);
  if (held.empty()) return store.put(key, std::move(value), deadline, std::move(executor), std::move(done));
  std::vector<Token> tokens;
  for (const auto& version : held) tokens.push_back(version.token);
  store.settle(key, std::move(tokens), std::move(value), deadline, std::move(executor), std::move(done));
}

}  // namespace louhi::store
