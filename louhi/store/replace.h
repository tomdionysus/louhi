//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <string>

#include "louhi/store/store.h"

namespace louhi::store {

// Writes `value` over whatever this node sees `key` hold: a put, or, where the
// key is unsettled, a settle of every version. Only for a key that one node
// alone writes, such as its own status, whose newest report is the true one.
// Completes as Store::put does; `conflicted` when another version arrived
// meanwhile, and the caller writes again.
void replace(Store& store, const std::string& key, Bytes value, Deadline deadline, Executor executor, Completion<Done> done);

}  // namespace louhi::store
