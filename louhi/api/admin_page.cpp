//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_page.h"

#include <memory>
#include <utility>

#include "louhi/api/admin_auth.h"

namespace louhi::api {

namespace http = dannan::http;

AdminUsers::AdminUsers(std::vector<dannan::admin::User> configured) : _configured(std::move(configured)) {}

std::vector<dannan::admin::User> AdminUsers::users() {
  auto out = _configured;
  for (auto& user : out) user.scopes = scopes_in_force(Grant(user.subject, user.scopes, 0));
  return out;
}

std::variant<Claims, std::string> NoIssuer::verify(std::string_view) const { return std::string("this node trusts no issuer of tokens"); }

void add_admin_page(http::Router& router, const dannan::admin::Api& admin, const http::StaticSite& site) {
  for (const auto method : {http::Verb::get, http::Verb::head})
    router.add(method, "/api/{path...}",
               [&admin](std::shared_ptr<http::Exchange> exchange) { admin.refuse(exchange, dannan::admin::Code::not_found(), "no such route"); });
  site.add_routes(router, "/");
}

}  // namespace louhi::api
