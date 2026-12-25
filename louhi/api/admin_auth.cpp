//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/admin_auth.h"

#include <algorithm>
#include <boost/asio/post.hpp>
#include <utility>
#include <variant>

namespace louhi::api {

std::vector<std::string> scopes_in_force(const Grant& grant) {
  std::vector<std::string> out;
  if (grant.admin()) out.push_back("louhi:admin");
  if (grant.reads_cluster()) out.push_back("louhi:read");
  const auto projects = grant.projects();
  if (!projects.empty()) out.emplace_back(projects_scope);
  for (const auto& project : projects)
    for (const auto action : {Action::read, Action::register_definitions, Action::run})
      if (grant.holds_action(project, action)) out.push_back("louhi:" + project + ":" + action_name(action));
  std::sort(out.begin(), out.end());
  return out;
}

AdminVerifier::AdminVerifier(const Authenticator& authenticator) : _authenticator(authenticator) {}

void AdminVerifier::verify(std::string credential, boost::asio::any_io_executor executor, std::function<void(dannan::admin::Verdict)> done) {
  dannan::admin::Verdict verdict;
  auto signed_in = _authenticator.authenticate_token(credential);
  if (auto* why = std::get_if<std::string>(&signed_in)) {
    verdict.why = std::move(*why);
  } else {
    const auto& grant = std::get<Grant>(signed_in);
    verdict.kind = dannan::admin::Verdict::Kind::resolved;
    verdict.principal.subject = grant.subject();
    verdict.principal.scopes = scopes_in_force(grant);
    verdict.expires_unix_ms = grant.expires_unix() * 1000;
  }
  boost::asio::post(executor, [done = std::move(done), verdict = std::move(verdict)]() mutable { done(std::move(verdict)); });
}

}  // namespace louhi::api
