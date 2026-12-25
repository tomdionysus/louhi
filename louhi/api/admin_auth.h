//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "dannan/admin/api.h"
#include "louhi/api/auth.h"

// Louhi's sign-in behind Dannan's admin kit: a credential resolved by the
// Authenticator, its grant said as the scopes the kit checks a route against.
//
// The kit's routes each need one fixed scope and Louhi's scopes name a project,
// so a grant in any project puts projects_scope in force beside its own. A
// project's routes are added at that, and their handlers demand the project's
// scope before they say anything of it.
namespace louhi::api {

// In force for a grant in some project, never taken from a token.
inline constexpr std::string_view projects_scope = "louhi:projects.read";

// The scopes a grant puts in force, sorted: louhi:admin, louhi:read, each
// project's actions by name (a * written out), and projects_scope. A project's
// scope never gives louhi:read, which shows the nodes and their addresses.
std::vector<std::string> scopes_in_force(const Grant& grant);

class AdminVerifier final : public dannan::admin::Verifier {
 public:
  // The authenticator outlives this and every answer it posts.
  explicit AdminVerifier(const Authenticator& authenticator);

  // A token good but with no scope of Louhi's is resolved with none in force,
  // so every route refuses it as forbidden.
  void verify(std::string credential, boost::asio::any_io_executor executor, std::function<void(dannan::admin::Verdict)> done) override;

 private:
  const Authenticator& _authenticator;
};

}  // namespace louhi::api
