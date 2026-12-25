//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// The Api's errors in the admin contract's table (Tir Admin's
// docs/admin-api.md, "Errors"). What a caller may do next hangs on the code:
// "timed_out" says a change may still be made and "unavailable" that it was
// not, so the two are never exchanged.

#include <gtest/gtest.h>

#include <string>

#include "louhi/api/admin_errors.h"

using louhi::api::admin_code;

namespace {

void expect(unsigned status, const std::string& code, unsigned wanted_status, const std::string& wanted) {
  const auto got = admin_code(status, code);
  EXPECT_EQ(got.name, wanted) << code;
  EXPECT_EQ(static_cast<unsigned>(got.status), wanted_status) << code;
}

}  // namespace

TEST(AdminErrors, TheContractsOwnCodesStay) {
  expect(400, "invalid", 400, "invalid");
  expect(403, "forbidden", 403, "forbidden");
  expect(404, "not_found", 404, "not_found");
  expect(500, "internal", 500, "internal");
}

TEST(AdminErrors, AWriteThatMayStillLandIsTimedOut) { expect(503, "not_confirmed", 503, "timed_out"); }

TEST(AdminErrors, AWriteTheStoreDidNotTakeIsUnavailable) { expect(503, "not_written", 503, "unavailable"); }

TEST(AdminErrors, ARuntimeThatDoesNotAnswerIsUnavailable) { expect(503, "runtime", 503, "unavailable"); }

TEST(AdminErrors, LouhisOwnAreInItsNamespaceAtTheirStatus) {
  expect(409, "quota", 409, "louhi.quota");
  expect(409, "capacity", 409, "louhi.capacity");
  expect(409, "conflict", 409, "louhi.conflict");
  expect(409, "elsewhere", 409, "louhi.elsewhere");
  expect(409, "full", 409, "louhi.full");
  expect(400, "image_refused", 400, "louhi.image_refused");
  expect(400, "image_not_found", 400, "louhi.image_not_found");
  expect(503, "image_unresolved", 503, "louhi.image_unresolved");
  expect(503, "capacity_unknown", 503, "louhi.capacity_unknown");
}

TEST(AdminErrors, AStatusOutsideTheTableIsInternal) { expect(418, "teapot", 500, "internal"); }
