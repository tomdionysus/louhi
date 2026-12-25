//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <string_view>

#include "dannan/admin/api.h"

namespace louhi::api {

// The admin contract's code for an error the Api answers (error_response's
// status and code). The contract's own where it says the same; otherwise
// louhi.<code> at the same status. One the table cannot carry is internal.
dannan::admin::Code admin_code(unsigned status, std::string_view code);

}  // namespace louhi::api
