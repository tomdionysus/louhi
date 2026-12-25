//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_errors.h"

#include <stdexcept>
#include <string>

namespace louhi::api {

using dannan::admin::Code;

dannan::admin::Code admin_code(unsigned status, std::string_view code) {
  if (code == "invalid") return Code::invalid();
  if (code == "forbidden") return Code::forbidden();
  if (code == "not_found") return Code::not_found();
  if (code == "internal") return Code::internal();
  // It may be made yet, so a caller reads before writing again.
  if (code == "not_confirmed") return Code::timed_out();
  // It was not made: the store took no write, or the runtime did not answer.
  if (code == "not_written" || code == "runtime") return Code::unavailable();
  try {
    return Code::own("louhi." + std::string(code), static_cast<dannan::http::Status>(status));
  } catch (const std::invalid_argument&) {
    return Code::internal();
  }
}

}  // namespace louhi::api
