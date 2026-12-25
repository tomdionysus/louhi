//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "dannan/admin/api.h"
#include "dannan/admin/sign_on.h"
#include "dannan/http/server.h"
#include "dannan/http/static_site.h"
#include "louhi/api/auth.h"

// The standalone dashboard page: who may sign on to it with a password, and
// where its files are served. The sign-on itself is the admin kit's.
namespace louhi::api {

// The configured users, each with the scopes Louhi puts in force for what the
// configuration grants (admin_auth.h), as for a token granted the same.
class AdminUsers final : public dannan::admin::UserStore {
 public:
  explicit AdminUsers(std::vector<dannan::admin::User> configured);
  std::vector<dannan::admin::User> users() override;

 private:
  const std::vector<dannan::admin::User> _configured;
};

// Refuses every token: the verifier of a node that trusts no issuer, where only
// the configured users sign on.
class NoIssuer final : public TokenVerifier {
 public:
  std::variant<Claims, std::string> verify(std::string_view token) const override;
};

// Serves the page at /, and its index for each of the page's own addresses. It
// takes every path no route before it has, so it goes last; a path of the admin
// API that is not a route stays the kit's 404. `admin` and `site` outlive the
// router.
void add_admin_page(dannan::http::Router& router, const dannan::admin::Api& admin, const dannan::http::StaticSite& site);

}  // namespace louhi::api
