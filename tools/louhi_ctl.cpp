//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// louhi-ctl: the API from a terminal (design, "API and sign-on"). It signs in
// to a Lugh by the device flow (RFC 8628), keeps the settings it signed in
// with in its configuration and the tokens in a credentials file only its
// owner can read, both YAML, refreshes the access token when less than a
// minute of it is left, and prints each answer's JSON on stdout. It exits 0
// for a 2xx answer, 1 for any other answer or failure, 2 for a usage error.
//
//   louhi-ctl login --issuer URL --client-id ID --endpoint URL... [--scope S]... [--ca FILE]
//   louhi-ctl logout
//   louhi-ctl list-projects
//   louhi-ctl put-project PROJECT [--description TEXT]
//   louhi-ctl describe-project PROJECT
//   louhi-ctl put-quota PROJECT FILE            a JSON quota; - reads stdin
//   louhi-ctl describe-quota PROJECT
//   louhi-ctl register-task-definition PROJECT FILE
//   louhi-ctl list-task-definition-families PROJECT
//   louhi-ctl list-task-definitions PROJECT FAMILY
//   louhi-ctl describe-task-definition PROJECT FAMILY REVISION
//   louhi-ctl run-task PROJECT FAMILY [--revision N] [--count N] [--client-token T]
//   louhi-ctl list-tasks PROJECT [--limit N] [--next ID]
//   louhi-ctl describe-task PROJECT TASK
//   louhi-ctl stop-task PROJECT TASK [--reason TEXT]
//   louhi-ctl list-nodes
//   louhi-ctl --version
//
// Before any command: --endpoint URL, repeatable (else $LOUHI_ENDPOINT, a
// list, else the configuration's), each node's API tried in turn until one
// answers (ctl.h, run()), --ca FILE (the roots an https endpoint and the issuer
// chain to; the system's when absent), --credentials FILE (else
// $LOUHI_CREDENTIALS, else ~/.config/louhi/credentials.yaml), --config FILE
// (else $LOUHI_CONFIG, else ~/.config/louhi/config.yaml when it exists).
//
// Settings are read by the stack's one reader (dannan/config/config.h): the
// configuration file, then the environment, then the flags. Its keys are
// issuer, client_id, endpoints (a list), scopes (a list), ca, credentials and
// tls.relaxations.outbound.{groups,peer}.refuse, which refuse a server without
// the post-quantum hybrid and one with a classical certificate, each otherwise
// taken with a WARN on stderr. login writes the first four, ca when given and
// any refusal, replacing the file whole.
//
// Everything but binding it to the world is louhi/ctl/ctl.h, where it is
// tested.

#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/io_context.hpp>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "dannan/config/environment.h"
#include "dannan/contract/time_source.h"
#include "dannan/crypto/openssl/standard.h"
#include "dannan/listen/connector.h"
#include "dannan/status/log.h"
#include "dannan/storage/file_system.h"
#include "louhi/api/client.h"
#include "louhi/api/tls.h"
#include "louhi/ctl/credential_file.h"
#include "louhi/ctl/ctl.h"
#include "lugh/client/https.h"

namespace {

namespace asio = boost::asio;

// One io context run on a thread of its own while a command waits on it.
struct Io {
  asio::io_context io;
  asio::executor_work_guard<asio::io_context::executor_type> work = asio::make_work_guard(io);
  std::thread thread{[this] { io.run(); }};
  ~Io() {
    work.reset();
    io.stop();
    thread.join();
  }
};

std::string read_file(const std::string& path) {
  if (path == "-") return std::string(std::istreambuf_iterator<char>(std::cin), {});
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot read " + path);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

}  // namespace

int main(int argc, char** argv) {
  // Before the io context, so they outlive every call it carries.
  const dannan::contract::SteadyTimeSource steady;
  const dannan::contract::SystemWallClock wall;
  const dannan::config::ProcessEnvironment environment;
  dannan::storage::PosixFileSystem files;
  const dannan::crypto::openssl::StandardSuite crypto;
  const dannan::status::ScopedLogger tls(std::make_shared<dannan::status::ConsoleSink>(wall, dannan::status::LogLevel::warn), "tls");
  const auto tuning = [&](const louhi::ctl::Trust& trust) { return louhi::api::outbound_tuning(crypto.suite(), tls, trust.groups, trust.peer); };

  Io io;
  louhi::ctl::Environment env;
  env.issuer = [&](const louhi::ctl::Trust& trust) { return std::make_shared<lugh::client::HttpsClient>(io.io, steady, environment, tuning(trust), trust.ca); };
  env.api = [&](const louhi::api::Endpoint& endpoint, const louhi::ctl::Trust& trust) {
    if (!endpoint.tls) return std::make_shared<louhi::api::Client>(io.io, endpoint, steady);
    const auto roots = trust.ca.empty() ? std::make_shared<dannan::listen::ClientTrust>(environment) : std::make_shared<dannan::listen::ClientTrust>(trust.ca);
    return std::make_shared<louhi::api::Client>(io.io, endpoint, steady, roots, tuning(trust));
  };
  env.file = [&files](const std::filesystem::path& path) { return std::make_unique<louhi::ctl::DiskCredentialFile>(path, files); };
  env.read = read_file;
  env.getenv = [&environment](const std::string& name) { return environment.get(name); };
  env.wall = &wall;
  env.steady = &steady;
  env.executor = io.io.get_executor();
  env.out = &std::cout;
  env.err = &std::cerr;
  return louhi::ctl::run(std::vector<std::string>(argv + 1, argv + argc), env);
}
