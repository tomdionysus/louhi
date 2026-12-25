//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// louhi-node: one node of Louhi (design, "The node"). A Dannan node that
// advertises "louhi" and runs the tasks placed on it through the container
// runtime, by the agent (agent/agent.h). It reports what it does as one JSON
// object per line on stdout:
//
//   {"event":"listening","id":"...","port":N}
//   {"event":"api","http":N,"https":N}                 when the API is served
//   {"event":"node.status","id":"...","health":"...","peers":N,"ready":true,"tasks":N,"passes":N,"conditions":N}
//                                                      every --node-status-ms, when given
//   {"event":"stopped"}
//
// It is run by Dannan's node program (dannan/supervise/node_program.h), which
// reads the settings, owns the Dannan node, and stops it on SIGTERM or SIGINT
// or after --node-seconds; a second signal stops it at once. Stopping it
// leaves the tasks running; a node started again adopts them.
//
// Every setting is also a key in a YAML file (--config PATH, $LOUHI_CONFIG,
// or <sysconfdir>/louhi/config.yaml when it exists: /etc/louhi for the
// package, /usr/local/etc/louhi for a source install), in secrets.yaml beside
// it, or a LOUHI_* variable, the flags winning (--help lists them).
//
//   louhi-node --cluster-key FILE --cluster-state DIR [--cluster-...]...
//              [--node-status-ms N] [--node-seconds N] [--node-drain-ms N]
//              [--node-io-threads N] [--log-level LEVEL] [--log-format text|json]
//              [--docker-socket PATH] [--allow-unenforced-memory]
//              [--allow-without-user-namespaces] [--allow-unbounded-storage]
//              [--registry DOMAIN]... [--registry-credential DOMAIN=USER:PASSWORD]...
//              [--api-http HOST:PORT] [--api-https HOST:PORT --api-tls-chain FILE --api-tls-key FILE]
//              [--lugh-issuer URL]... [--lugh-ca FILE]
//              [--admin-cors-origin ORIGIN]... [--dashboard [--dashboard-root DIR] [--dashboard-spa false]]
//              [--lir [--lir-tls [--lir-tls-trust FILE]]
//               [--lir-client-id ID (--lir-client-key DER --lir-client-kid KID | --lir-client-secret S)]]
//   louhi-node --version | --help
//   louhi-node --cluster-key FILE --cluster-state DIR --retire NODE_ID...
//
// --retire is an operator's word that a node has left the cluster for good
// (the maintainer, 2026-11-17, as lir-node has it): Dannan takes it out of this node's
// agreed roster (Nodes::retire), so the partition reading no longer counts
// it. Dannan never drops a member for being absent, so a node gone for good
// counts against the majority until it is retired. It runs with this node
// stopped, since it opens the node's state, and is refused while the node
// runs (the state lock). Run it on each node in turn. It prints one line a
// node, {"event":"retire","id":"...","retired":true}, false when the node was
// not a member. Retiring a node that is still running does not last: it is a
// member again when it is next seen to join.
//
// With --lir, events are published to Lir (design, "Events"), its nodes found
// in Dannan's roster. With --lir-client-id, the node signs in to Lir with a
// token from the Lugh issuers, by the client-credentials grant, trying each in
// turn (Lugh's TokenSource); without it, with no password.
//
// The API (design, "API and sign-on") is served when at least one of
// --api-http and --api-https is given, and someone may sign in: at least one
// Lugh issuer, or at least one user in the file's admin.users, who signs on to
// the admin API with a password. /v1 takes an issuer's tokens only. A build
// without the Lugh plugin (LOUHI_BUILD_LUGH off) serves no API.
//
// Images come only from the registries listed (--registry, by domain;
// docker.io for Docker Hub): none listed allows none. A tag is resolved to a
// digest when a definition is registered (design, "Images in detail").
//
// The records are on Dagda's register map, shared with the other nodes, or in
// memory: there they hold only what was declared since this node started, so
// the node treats them as never whole and removes nothing it does not
// recognise. Tasks run through the API are placed on the node that took them
// (step 6 places across nodes).

#include <boost/asio/io_context.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/thread_pool.hpp>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "dannan/admin/api.h"
#include "dannan/admin/common.h"
#include "dannan/admin/dannan_routes.h"
#include "dannan/admin/sign_on.h"
#include "dannan/config/config.h"
#include "dannan/config/environment.h"
#include "dannan/contract/time_source.h"
#include "dannan/crypto/openssl/adapters.h"
#include "dannan/crypto/openssl/standard.h"
#include "dannan/crypto/relaxation.h"
#include "dannan/http/static_site.h"
#include "dannan/identity/cluster_key.h"
#include "dannan/json/json.h"
#include "dannan/node.h"
#include "dannan/ports.h"
#include "dannan/status/log.h"
#include "dannan/storage/file_system.h"
#include "dannan/supervise/node_program.h"
#include "louhi/agent/agent.h"
#include "louhi/agent/store_bindings.h"
#include "louhi/api/admin_auth.h"
#include "louhi/api/admin_node.h"
#include "louhi/api/admin_page.h"
#include "louhi/api/admin_routes.h"
#include "louhi/api/admin_task_routes.h"
#include "louhi/api/api.h"
#include "louhi/api/auth.h"
#include "louhi/api/http.h"
#include "louhi/api/tls.h"
#include "louhi/events/events.h"
#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/model/names.h"
#include "louhi/node/reporter.h"
#include "louhi/node/settler.h"
#include "louhi/runtime/docker/docker_driver.h"
#include "louhi/runtime/host_files.h"
#include "louhi/runtime/registries.h"
#include "louhi/store/memory_store.h"
#ifdef LOUHI_WITH_DAGDA
#include "dagda/context.h"
#include "dagda/domain/wrap.h"
#include "dagda/node.h"
#include "dagda/store/local_store_files.h"
#include "louhi/store/dagda_space.h"
#include "louhi/store/dagda_store.h"
#endif
#include "louhi/version.h"
#ifdef LOUHI_WITH_LUGH
#include "louhi/auth/lugh.h"
#include "lugh/client/relying_party.h"
#endif
#ifdef LOUHI_WITH_LIR
#include "louhi/events/lir.h"
#endif

namespace {

using namespace std::chrono_literals;
namespace asio = boost::asio;

// What main makes once and everything here is handed: the process's own adapters
// of Dannan's ports. main keeps them past every thread that uses them.
struct Host {
  const dannan::contract::TimeSource& steady;
  const dannan::contract::WallClock& wall;
  const dannan::config::Environment& environment;
  dannan::storage::FileSystem& files;
  const dannan::crypto::Suite& suite;
};

// The classical TLS the node admits, each case by name and by what it lets
// through: a caller of the API, and an issuer the node calls.
struct Admitted {
  const char* name;
  const char* allows;
};
constexpr Admitted api_groups{"api.groups", "key exchange with an API caller without the post-quantum hybrid"};
constexpr Admitted api_certificate{"api.certificate", "a classical certificate on the API's listener"};
constexpr Admitted outbound_groups{"outbound.groups", "key exchange with an issuer without the post-quantum hybrid"};
constexpr Admitted outbound_peer{"outbound.peer", "an issuer's classical certificate"};

// Louhi's own settings, as read. The cluster's, the log's and the node's are
// Dannan's, read by its node program.
struct Options {
  std::filesystem::path state;
  std::filesystem::path key;
  std::vector<dannan::identity::NodeId> retire;
  std::string docker_socket = "/var/run/docker.sock";
  bool allow_unenforced_memory = false;
  bool allow_without_user_namespaces = false;
  bool allow_unbounded_storage = false;
  std::chrono::hours retain_finished{24};
  std::map<std::string, std::string> host_directories;
  std::string output_directory;
  uint32_t offer_cpu_millis = 0;
  uint32_t offer_memory_mib = 0;
  // Records in Dagda (the default) or, with --store-memory, in memory.
  bool store_dagda = true;
  std::vector<std::string> registries;
  std::map<std::string, louhi::runtime::RegistryCredential> registry_credentials;
  std::optional<dannan::net::Endpoint> api_http;
  std::optional<dannan::net::Endpoint> api_https;
  std::string api_tls_chain;
  std::string api_tls_key;
  dannan::crypto::Relaxation api_groups;
  dannan::crypto::Relaxation api_certificate;
  dannan::crypto::Relaxation outbound_groups;
  dannan::crypto::Relaxation outbound_peer;
  std::vector<std::string> lugh_issuers;
  std::string lugh_ca;
  std::vector<std::string> admin_cors_origins;
  // Each holds a password's stored form, a secret.
  std::vector<dannan::admin::User> admin_users;
  bool dashboard = false;
  std::filesystem::path dashboard_root = LOUHI_DEFAULT_DASHBOARD;
  bool dashboard_spa = true;
  // Dannan's, as it reads it, for what the admin API says of the clock.
  std::chrono::milliseconds clock_offset_bound{0};
  bool lir = false;
  bool lir_tls = false;
  std::string lir_tls_trust;
  std::string lir_client_id;
  std::string lir_client_key;
  std::string lir_client_kid;
  std::string lir_client_secret;
};

dannan::net::Endpoint endpoint(const std::string& text) {
  const auto colon = text.rfind(':');
  if (colon == std::string::npos) throw std::runtime_error("expected HOST:PORT, got " + text);
  return {text.substr(0, colon), static_cast<uint16_t>(std::stoi(text.substr(colon + 1)))};
}

// Louhi's settings, each with its flag and its variable (LOUHI_ and the key in
// capitals), beside those Dannan's node program reads.
void add_settings(dannan::config::Reader& out) {
  using Kind = dannan::config::Setting::Kind;
  const auto add = [&](std::string key, Kind kind, std::string flag, std::string what) {
    std::string variable = "LOUHI_";
    for (const char c : key) variable += c == '.' ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    out.settings.push_back({std::move(key), kind, std::move(flag), std::move(variable), std::move(what)});
  };
  add("command.retire", Kind::list, "--retire", "a node id to take out of the agreed roster, with this node stopped; then stop");
  add("runtime.docker_socket", Kind::value, "--docker-socket", "the Docker Engine's local socket");
  add("runtime.allow_unenforced_memory", Kind::toggle, "--allow-unenforced-memory", "launch tasks even where the runtime cannot enforce memory limits");
  add("runtime.allow_without_user_namespaces", Kind::toggle, "--allow-without-user-namespaces",
      "launch tasks even where the runtime has no user namespaces (root in a container is root on the node)");
  add("runtime.allow_unbounded_storage", Kind::toggle, "--allow-unbounded-storage",
      "launch tasks even where the runtime cannot bound their storage (Docker needs overlay2 on xfs with project quotas)");
  add("runtime.retain_finished_hours", Kind::value, "--retain-finished-hours",
      "hours a finished task's containers and volumes are kept, for its logs, after it stopped; 24 when absent");
  add("runtime.host_directories", Kind::list, "--host-directory",
      "NAME=PATH: a host directory tasks may mount read-only, by NAME, at a path inside it; a list");
  add("runtime.output_directory", Kind::value, "--output-directory",
      "where each task's output volumes are made, one directory each, bounded by xfs project quotas");
  add("runtime.offer_cpu_millis", Kind::value, "--offer-cpu-millis",
      "the CPU this node offers tasks, in thousandths of a core, on a shared machine; all of it when absent");
  add("runtime.offer_memory_mib", Kind::value, "--offer-memory-mib", "the memory this node offers tasks, in MiB, on a shared machine; all of it when absent");
  add("store.memory", Kind::toggle, "--store-memory",
      "keep the records in memory, held only since this node started and shared with no other node (tests and trials); by default they are in Dagda's "
      "register map, shared and kept, which needs Dannan's key custody (cluster.custody.*)");
  add("registries.allow", Kind::list, "--registry", "a registry images may come from, by domain (docker.io for Docker Hub); none allows none");
  add("registries.credentials", Kind::list, "--registry-credential",
      "DOMAIN=USER:PASSWORD, or DOMAIN=:IDENTITY_TOKEN, for an allowed registry; keep them in secrets.yaml");
  add("api.http", Kind::value, "--api-http", "HOST:PORT for the API over plain HTTP");
  add("api.https", Kind::value, "--api-https", "HOST:PORT for the API over HTTPS");
  add("api.tls_chain", Kind::value, "--api-tls-chain", "the HTTPS certificate chain, PEM, leaf first");
  add("api.tls_key", Kind::value, "--api-tls-key", "the HTTPS certificate's key, PEM");
  add("lugh.issuer", Kind::list, "--lugh-issuer", "a trusted Lugh, as its tokens name it");
  add("lugh.ca", Kind::value, "--lugh-ca", "the roots the issuers' HTTPS chains to; the system's when absent");
  add("admin.cors_origins", Kind::list, "--admin-cors-origin",
      "an origin whose pages may call the admin API, as a browser names it (https://admin.example); a list, none by default");
  // A list of maps, so it has neither flag nor variable.
  out.settings.push_back(
      {"admin.users", Kind::node, "", "",
       "who signs on to the admin API with a password: a list of {username, argon2id, scopes}, each as dannan-admin user prints it; keep it in "
       "secrets.yaml"});
  add("dashboard.enabled", Kind::toggle, "--dashboard", "serve the dashboard on the API's listeners: the page, and the console plugin's manifest and module");
  add("dashboard.root", Kind::value, "--dashboard-root", "the built dashboard's directory; <prefix>/share/louhi/dashboard when absent");
  add("dashboard.spa", Kind::toggle, "--dashboard-spa", "answer the page's own addresses with the page, so that one can be opened directly; on when absent");
  add("lir.enabled", Kind::toggle, "--lir", "publish events to Lir, its nodes found in Dannan's roster");
  add("lir.tls", Kind::toggle, "--lir-tls", "connect to Lir over TLS");
  add("lir.tls_trust", Kind::value, "--lir-tls-trust", "the roots Lir's certificate chains to, PEM; the system's when absent");
  add("lir.client_id", Kind::value, "--lir-client-id", "this node's Lugh client, for its token to Lir");
  add("lir.client_key", Kind::value, "--lir-client-key", "the client's signing key, PKCS#8 DER (private_key_jwt)");
  add("lir.client_kid", Kind::value, "--lir-client-kid", "the signing key's kid, as registered in Lugh");
  add("lir.client_secret", Kind::value, "--lir-client-secret", "the client's secret (client_secret_basic); keep it in secrets.yaml");
  for (const auto& admitted : {api_groups, api_certificate, outbound_groups, outbound_peer})
    dannan::supervise::add_relaxation_setting(out, "LOUHI", admitted.name, admitted.allows);
}

// Throws for a setting that cannot be used. `node` is what Dannan read, to
// which Louhi's rules are applied.
Options parse(const dannan::config::Settings& settings, dannan::NodeConfig& node) {
  Options out;
  for (const auto& text : settings.list("command.retire")) {
    const auto id = dannan::identity::NodeId::parse(text);
    if (!id) throw settings.refuse("command.retire", "a node id, 32 hex digits");
    out.retire.push_back(*id);
  }
  // Louhi's own rule: a state and a cluster key, always.
  if (!settings.find("cluster.state") || !settings.find("cluster.key")) throw std::runtime_error("--cluster-key and --cluster-state are required");
  out.state = node.state_path;
  out.key = settings.path_of("cluster.key").value_or("");
  node.version = std::string("louhi-node ") + louhi::kVersion;
  // A sample a heartbeat, unless the operator said otherwise.
  if (!settings.find("cluster.telemetry_ms")) node.telemetry_interval = node.heartbeat;
  out.docker_socket = settings.path_of("runtime.docker_socket").value_or(out.docker_socket);
  out.allow_unenforced_memory = settings.toggle("runtime.allow_unenforced_memory").value_or(false);
  out.allow_without_user_namespaces = settings.toggle("runtime.allow_without_user_namespaces").value_or(false);
  out.allow_unbounded_storage = settings.toggle("runtime.allow_unbounded_storage").value_or(false);
  out.retain_finished = std::chrono::hours(settings.number("runtime.retain_finished_hours", 0, 8760).value_or(24));
  for (const auto& entry : settings.list("runtime.host_directories")) {
    const auto equals = entry.find('=');
    if (equals == std::string::npos || !louhi::model::is_name(entry.substr(0, equals)) || equals + 1 >= entry.size() || entry[equals + 1] != '/')
      throw settings.refuse("runtime.host_directories", "NAME=PATH, NAME a name and PATH absolute");
    if (!out.host_directories.emplace(entry.substr(0, equals), entry.substr(equals + 1)).second)
      throw settings.refuse("runtime.host_directories", "each NAME once");
  }
  out.output_directory = settings.path_of("runtime.output_directory").value_or("");
  out.offer_cpu_millis = static_cast<uint32_t>(settings.number("runtime.offer_cpu_millis", 1, 4'000'000).value_or(0));
  out.offer_memory_mib = static_cast<uint32_t>(settings.number("runtime.offer_memory_mib", 4, 1'073'741'824).value_or(0));
  // The records in Dagda by default (the maintainer, 2026-11-24); in memory
  // when asked, or when this louhi-node is built without Dagda.
#ifdef LOUHI_WITH_DAGDA
  out.store_dagda = !settings.toggle("store.memory").value_or(false);
#else
  out.store_dagda = false;
#endif
  // Dagda seals its ledgers under the node-local key, from Dannan's custody.
  if (out.store_dagda && !node.custody)
    throw std::runtime_error(
        "the records are kept in Dagda, which needs Dannan's key custody: set cluster.custody.*, or --store-memory for a node "
        "that keeps them in memory");
  out.registries = settings.list("registries.allow");
  for (const auto& entry : settings.list("registries.credentials")) {
    // A user name never holds ':' (RFC 7617), so the first ':' ends it; an
    // empty one means the rest is an identity token. The entry is a secret,
    // so a refusal never quotes it.
    const auto equals = entry.find('=');
    const auto colon = equals == std::string::npos ? std::string::npos : entry.find(':', equals + 1);
    if (colon == std::string::npos) throw std::runtime_error("a registry credential is not DOMAIN=USER:PASSWORD or DOMAIN=:IDENTITY_TOKEN");
    louhi::runtime::RegistryCredential credential;
    const std::string user = entry.substr(equals + 1, colon - equals - 1);
    if (user.empty()) {
      credential.identity_token = entry.substr(colon + 1);
    } else {
      credential.username = user;
      credential.password = entry.substr(colon + 1);
    }
    if (!out.registry_credentials.emplace(entry.substr(0, equals), std::move(credential)).second) throw std::runtime_error("a registry has two credentials");
  }
  if (const auto http = settings.text("api.http")) out.api_http = endpoint(*http);
  if (const auto https = settings.text("api.https")) out.api_https = endpoint(*https);
  out.api_tls_chain = settings.path_of("api.tls_chain").value_or("");
  out.api_tls_key = settings.path_of("api.tls_key").value_or("");
  const auto relaxation = [&](const Admitted& admitted) { return dannan::supervise::relaxation_setting(settings, admitted.name, admitted.allows); };
  out.api_groups = relaxation(api_groups);
  out.api_certificate = relaxation(api_certificate);
  out.outbound_groups = relaxation(outbound_groups);
  out.outbound_peer = relaxation(outbound_peer);
  out.lugh_issuers = settings.list("lugh.issuer");
  out.lugh_ca = settings.path_of("lugh.ca").value_or("");
  out.admin_cors_origins = settings.list("admin.cors_origins");
  try {
    out.admin_users = dannan::admin::users_from(settings.node("admin.users"));
  } catch (const std::invalid_argument& bad) {
    throw std::runtime_error(std::string("admin.users: ") + bad.what());
  }
  out.dashboard = settings.toggle("dashboard.enabled").value_or(false);
  out.dashboard_root = settings.path_of("dashboard.root").value_or(out.dashboard_root);
  out.dashboard_spa = settings.toggle("dashboard.spa").value_or(true);
  out.clock_offset_bound = node.clock_offset_bound;
  out.lir = settings.toggle("lir.enabled").value_or(false);
  out.lir_tls = settings.toggle("lir.tls").value_or(false);
  out.lir_tls_trust = settings.path_of("lir.tls_trust").value_or("");
  out.lir_client_id = settings.text("lir.client_id").value_or("");
  out.lir_client_key = settings.path_of("lir.client_key").value_or("");
  out.lir_client_kid = settings.text("lir.client_kid").value_or("");
  out.lir_client_secret = settings.text("lir.client_secret").value_or("");
  if (!out.lir_client_id.empty()) {
    if (out.lugh_issuers.empty()) throw std::runtime_error("--lir-client-id needs a --lugh-issuer to get its token from");
    if (out.lir_client_key.empty() == out.lir_client_secret.empty())
      throw std::runtime_error("--lir-client-id needs exactly one of --lir-client-key and --lir-client-secret");
    if (!out.lir_client_key.empty() && out.lir_client_kid.empty()) throw std::runtime_error("--lir-client-key needs --lir-client-kid");
  }
  if (out.api_https && (out.api_tls_chain.empty() || out.api_tls_key.empty())) throw std::runtime_error("--api-https needs --api-tls-chain and --api-tls-key");
  if ((out.api_http || out.api_https) && out.lugh_issuers.empty() && out.admin_users.empty())
    throw std::runtime_error("the API needs a --lugh-issuer or a user in admin.users: there is no anonymous sign-in");
  if (out.dashboard && !out.api_http && !out.api_https) throw std::runtime_error("--dashboard needs --api-http or --api-https to be served on");
  return out;
}

[[maybe_unused]] std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot read " + path);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

// --retire: opens the node's state without starting it, retires each node,
// and stops. 0 when every retire ran; 1 if the state could not be opened
// (the node is running) or a node could not be retired (this node itself).
int retire(const Options& options, const Host& host, const dannan::NodeConfig& config) {
  try {
    dannan::status::ConsoleSink log(host.wall, dannan::status::LogLevel::warn);
    asio::io_context io;
    dannan::Node node(io, dannan::Ports{host.steady, host.wall, host.environment, host.files, log, host.suite}, config);
    for (const auto& id : options.retire) {
      const bool retired = node.context().nodes().retire(id);
      std::cout << "{\"event\":\"retire\",\"id\":\"" + dannan::identity::to_string(id) + "\",\"retired\":" + (retired ? "true" : "false") + "}" << std::endl;
    }
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "louhi-node: " << error.what() << "\n";
    return 1;
  }
}

#ifdef LOUHI_WITH_DAGDA
using Dagda = dagda::Node;
#else
struct Dagda;
#endif

// Louhi's io context and its threads. They are Louhi's own, not the node
// program's: the Api's and the Dagda space's completions name their object, so
// those objects stand until the threads that run them have ended, and the
// program says nothing of when its own end. The context outlives Dagda's node,
// whose workers hold the last completions, and with them strands of this
// context, until it goes (a crash on an early stop, 2026-12-11).
class Io {
 public:
  Io() : _work(asio::make_work_guard(_context)) {}
  ~Io() { end(); }
  Io(const Io&) = delete;
  Io& operator=(const Io&) = delete;

  asio::io_context& context() { return _context; }
  asio::io_context::executor_type executor() { return _context.get_executor(); }
  // A timer, for the store, the agent, the reporter and the service token.
  std::function<void(std::chrono::milliseconds, std::function<void()>)> after() {
    return [this](std::chrono::milliseconds delay, std::function<void()> fn) {
      auto timer = std::make_shared<asio::steady_timer>(_context, delay);
      timer->async_wait([timer, fn = std::move(fn)](const boost::system::error_code& failed) {
        if (!failed) fn();
      });
    };
  }
  void start(int threads) {
    for (int i = 0; i < threads; ++i) _threads.emplace_back([this] { _context.run(); });
  }
  // Joins the threads; what is still queued is destroyed unrun with the
  // context. Not on one of them.
  void end() {
    _work.reset();
    _context.stop();
    for (auto& thread : _threads) thread.join();
    _threads.clear();
  }

 private:
  asio::io_context _context;
  asio::executor_work_guard<asio::io_context::executor_type> _work;
  std::vector<std::thread> _threads;
};

// Everything Louhi runs on a started Dannan node, wired by hand. Made, started,
// drained, stopped and freed in that order, on the main thread; freed only once
// the threads of `io` have ended, since their handlers name what is here.
class Hosted {
 public:
  Hosted(dannan::supervise::Program& program, const Options& options, const Host& host, Io& io, Dagda* dagda)
      : _program(program),
        _options(options),
        _host(host),
        _context(program.context()),
        _self(_context.identity().id()),
        _logger(_context.logger("louhi.node")),
        _io(io),
        _store(open_records(dagda)),
        _desired(_store, _self, _context.logger("louhi.desired")),
        _reports(_store, _io.executor(), _context.logger("louhi.reports")),
        _driver(std::make_shared<louhi::runtime::docker::LocalHttp>(_io.executor(), options.docker_socket), _host.steady,
                louhi::runtime::Registries(options.registries, options.registry_credentials),
                {options.host_directories, options.output_directory, &_host_files}) {
    make_events();
    const louhi::agent::Clock clock{&_host.steady, &_host.wall, _io.after()};

    louhi::agent::Policy policy;
    policy.allow_unenforced_memory = options.allow_unenforced_memory;
    policy.allow_without_user_namespaces = options.allow_without_user_namespaces;
    policy.allow_unbounded_storage = options.allow_unbounded_storage;
    policy.retain_finished = options.retain_finished;
    louhi::agent::Reports& agent_reports = _event_reports ? static_cast<louhi::agent::Reports&>(*_event_reports) : _reports;
    _agent = std::make_shared<louhi::agent::Agent>(_driver, _desired, agent_reports, _self, clock, _io.executor(), _context.logger("louhi.agent"), policy);

    louhi::node::Facts fixed;
    fixed.self = _self;
    fixed.allow_unenforced_memory = options.allow_unenforced_memory;
    fixed.allow_without_user_namespaces = options.allow_without_user_namespaces;
    fixed.allow_unbounded_storage = options.allow_unbounded_storage;
    fixed.offer_cpu_millis = options.offer_cpu_millis;
    fixed.offer_memory_mib = options.offer_memory_mib;
    louhi::node::StatusReporter::Publish publish;
    if (_events) publish = [this](const louhi::model::NodeStatus& status) { _events->node_status(status); };
    _reporter = std::make_shared<louhi::node::StatusReporter>(_driver, _desired, _store, std::move(fixed), clock, _io.executor(), _logger, std::move(publish),
                                                              [this](const louhi::node::Check& check, std::chrono::milliseconds valid_for) {
                                                                _context.readiness().set(check.name, check.health, check.reason, valid_for);
                                                              });

    _settler = std::make_shared<louhi::node::Settler>(_store, _self, _io.after(), _io.executor(), _context.logger("louhi.settler"),
                                                      [agent = _agent] { agent->poke(); });

    _api.emplace(_store, _host.wall, _self, _driver, _io.executor(), _context.logger("louhi.api"), louhi::store::Deadline(10'000), _events.get());
  }
  // A password being hashed names the sign-on, so the last one ends first; the
  // threads of `io`, which post them, have ended.
  ~Hosted() {
    if (_hashing) _hashing->join();
  }
  Hosted(const Hosted&) = delete;
  Hosted& operator=(const Hosted&) = delete;

  // Throws when a listener cannot be opened; stop() is then still owed.
  void start() {
    _context.nodes().advertise("louhi", {});
#ifdef LOUHI_WITH_LUGH
    if (_service_token) _service_token->start();
#endif
#ifdef LOUHI_WITH_LIR
    if (_lir) _lir->start();
#endif
    // Desired state moving is a prompt to the agent, never the change itself.
    for (const auto& prefix : {louhi::model::tasks_prefix(""), louhi::model::task_stops_prefix(""), std::string("taskdef/")})
      _watches.push_back(_store.watch(prefix, _io.executor(), [agent = _agent] { agent->poke(); }));
#ifdef LOUHI_WITH_DAGDA
    // Loaded and caught up with the peers once the node is up; its watchers,
    // the agent's included, are prompted as it is.
    if (_dagda_store) _dagda_store->start();
#endif
    _agent->start();
    _settler->start();
    dannan::json::object line;
    line["event"] = "listening";
    line["id"] = dannan::identity::to_string(_self);
    line["port"] = _program.node().port();
    _program.say(line);
    serve();
    _reporter->start();
  }

  // Calls `done` when the agent's pass in flight has finished. Waits on nothing.
  void drain(std::function<void()> done) { _agent->stop(std::move(done)); }

  // Adds Louhi's fields to a status line. Waits on nothing; thread-safe.
  void describe(dannan::json::object& line) const {
    const auto last = _reporter->last();
    line["ready"] = last && last->ready;
    line["tasks"] = last ? static_cast<uint64_t>(last->tasks) : 0;
    line["passes"] = static_cast<uint64_t>(_agent->passes());
    line["conditions"] = last ? static_cast<uint64_t>(last->conditions.size()) : 0;
  }

  // Before the Dannan node stops. Waits at most 10 s for Lir's client and as
  // long as the server's stop says; not on an io thread.
  void stop() {
    _reporter->stop();
    if (_server) _server->stop();
#ifdef LOUHI_WITH_LUGH
    if (_lugh) _lugh->stop();
#endif
    _settler->stop();
    for (const auto watch : _watches) _store.unwatch(watch);
    _watches.clear();
    // Stopped by the drain already, but for a start that failed.
    _agent->stop([] {});
#ifdef LOUHI_WITH_LIR
    // A clean stop sends DISCONNECT, so the will does not run: the node's
    // retained status is cleared here first, as the will would have.
    if (_lir) {
      _events->node_gone();
      auto stopped = std::make_shared<std::promise<void>>();
      auto future = stopped->get_future();
      _lir->stop([stopped] { stopped->set_value(); });
      if (future.wait_for(10s) != std::future_status::ready) _logger.warn("Lir's client did not stop within 10 s; stopping anyway");
      if (_lir->dropped() > 0) _logger.warn(std::to_string(_lir->dropped()) + " events were not taken by Lir");
    }
#endif
#ifdef LOUHI_WITH_LUGH
    if (_service_token) _service_token->stop();
#endif
    _context.nodes().withdraw("louhi");
#ifdef LOUHI_WITH_DAGDA
    if (_dagda_store) _dagda_store->stop();
#endif
  }

 private:
  // The records: on Dagda's register map when its node is given, else in
  // memory, held only since this node started.
  louhi::store::Store& open_records([[maybe_unused]] Dagda* dagda) {
#ifdef LOUHI_WITH_DAGDA
    if (dagda) {
      _records_space = std::make_unique<louhi::store::DagdaSpace>(dagda->context(), std::chrono::milliseconds(30'000), _context.logger("louhi.store"));
      louhi::store::DagdaStore::Options store_options;
      store_options.after = _io.after();
      _dagda_store = std::make_shared<louhi::store::DagdaStore>(*_records_space, _io.executor(), _context.logger("louhi.store"), store_options);
      return *_dagda_store;
    }
#endif
    return _memory_store.emplace(louhi::store::MemoryStore::Whole::never);
  }

  // Events on Lir, when asked for: the agent's reports and the node's status
  // are published as well as stored.
  void make_events() {
    if (!_options.lir) return;
#ifdef LOUHI_WITH_LIR
    louhi::events::LirConfig lir_config;
    lir_config.nodes = &_context.nodes();
    if (_options.lir_tls) {
      lir::client::Tls tls;
      tls.trust = _options.lir_tls_trust;
      lir_config.tls = std::move(tls);
    }
    lir_config.client_id = "louhi-" + dannan::identity::to_string(_self);
    if (!_options.lir_client_id.empty()) {
#ifdef LOUHI_WITH_LUGH
      // Lugh's TokenSource: every trusted issuer, in order, failing over.
      lugh::client::TokenSource::Settings token;
      token.issuers = _options.lugh_issuers;
      token.identity.client_id = _options.lir_client_id;
      if (!_options.lir_client_key.empty()) {
        const std::string der = read_file(_options.lir_client_key);
        token.identity.method = lugh::client::ClientIdentity::Method::private_key_jwt;
        token.identity.key = std::make_shared<const dannan::identity::SigningKey>(
            dannan::identity::SigningKey::from_pkcs8(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(der.data()), der.size())));
        token.identity.kid = _options.lir_client_kid;
      } else {
        token.identity.method = lugh::client::ClientIdentity::Method::client_secret_basic;
        token.identity.secret = std::make_shared<const dannan::identity::Secret>(
            std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(_options.lir_client_secret.data()), _options.lir_client_secret.size()));
      }
      _token_https = std::make_unique<lugh::client::HttpsClient>(_io.context(), _host.steady, _host.environment, outbound(), _options.lugh_ca);
      _service_token = lugh::client::TokenSource::make(*_token_https, _io.executor(), std::move(token), _host.steady, _host.wall);
      lir_config.password = [source = _service_token] { return source->current(); };
#else
      throw std::runtime_error("this build has no Lugh plugin, so it cannot get a token for Lir");
#endif
    }
    _lir = std::make_unique<louhi::events::LirPublisher>(_io.executor(), std::move(lir_config), louhi::events::node_topic(_self), _host.steady,
                                                         _context.logger("louhi.lir"));
    _events = std::make_unique<louhi::events::Events>(*_lir, _self, _host.wall);
    _event_reports = std::make_unique<louhi::events::EventReports>(_reports, _desired, *_events);
#else
    throw std::runtime_error("this build has no Lir client, so it publishes no events");
#endif
  }

  // The TLS lists an issuer is called with.
  [[maybe_unused]] dannan::listen::TlsTuning outbound() const {
    return louhi::api::outbound_tuning(_host.suite, _context.logger("louhi.tls"), _options.outbound_groups, _options.outbound_peer);
  }

  // The API, when a listener is given; parse() has seen that someone may sign in.
  void serve() {
    if (!_options.api_http && !_options.api_https) return;
#ifdef LOUHI_WITH_LUGH
    if (!_options.lugh_issuers.empty()) {
      louhi::auth::LughConfig lugh_config;
      lugh_config.issuers = _options.lugh_issuers;
      lugh_config.ca_path = _options.lugh_ca;
      lugh_config.tls = outbound();
      _lugh = std::make_unique<louhi::auth::LughPlugin>(_io.context(), std::move(lugh_config), _host.steady, _host.wall, _host.environment);
      _lugh->start();
    }
    const louhi::api::TokenVerifier& tokens = _lugh ? static_cast<const louhi::api::TokenVerifier&>(_lugh->verifier()) : _no_issuer;
    _authenticator = std::make_unique<louhi::api::Authenticator>(tokens, _host.wall);
    louhi::api::HttpConfig http;
    if (_options.api_http) http.plain = louhi::api::HttpListen{_options.api_http->host, _options.api_http->port};
    if (_options.api_https) {
      louhi::api::HttpsListen https;
      https.host = _options.api_https->host;
      https.port = _options.api_https->port;
      https.certificates.chain = _options.api_tls_chain;
      https.certificates.key = _options.api_tls_key;
      https.tuning = louhi::api::listener_tuning(_host.suite, _context.logger("louhi.tls"), _options.api_groups, _options.api_certificate);
      http.tls = std::move(https);
    }
    _admin_verifier = std::make_unique<louhi::api::AdminVerifier>(*_authenticator);
    if (!_options.admin_users.empty()) make_sign_on();
    dannan::admin::Verifier& verifier = _verifiers ? static_cast<dannan::admin::Verifier&>(*_verifiers) : *_admin_verifier;
    dannan::admin::ApiOptions admin;
    admin.service = "louhi";
    admin.version = louhi::kVersion;
    admin.cors_origins = _options.admin_cors_origins;
    _admin = std::make_unique<dannan::admin::Api>(std::move(admin), verifier, _host.steady, _host.wall, _io.executor(), _context.logger("louhi.admin"));
    _admin_routes = std::make_unique<louhi::api::AdminRoutes>(_store, _host.wall, _host.suite.hash, _io.executor(), _context.logger("louhi.admin"));
    _admin_routes->add(*_admin);
    _admin_task_routes = std::make_unique<louhi::api::AdminTaskRoutes>(_store, *_api, _context.logger("louhi.admin"));
    _admin_task_routes->add(*_admin);
    if (_sign_on) _sign_on->add_routes(*_admin);
    add_fixed_routes();
    _server = std::make_unique<louhi::api::HttpServer>(_io.context(), *_api, *_authenticator, _host.steady, std::move(http), _context.logger("louhi.http"),
                                                       _admin.get(), [this](dannan::http::Router& router) {
                                                         _admin_common->install(router);
                                                         if (_page) louhi::api::add_admin_page(router, *_admin, *_page);
                                                       });
    _server->start();
    dannan::json::object line;
    line["event"] = "api";
    line["http"] = _server->port();
    line["https"] = _server->tls_port();
    _program.say(line);
#else
    throw std::runtime_error("this build has no Lugh plugin, so it serves no API");
#endif
  }

#ifdef LOUHI_WITH_LUGH
  // The configured users' password sign-on, beside the issuers' tokens. Hashes
  // one password, on this thread.
  void make_sign_on() {
    _admin_users = std::make_unique<louhi::api::AdminUsers>(_options.admin_users);
    for (const auto& user : _admin_users->users())
      if (user.scopes.empty()) _logger.warn("admin.users: " + user.username + " holds no scope of Louhi's, so may sign on and read nothing");
    if (_options.api_http) _logger.warn("admin.users: a password sent to api.http is sent in clear");
    _hashing.emplace(1);
    _sign_on = std::make_unique<dannan::admin::PasswordSignOn>(dannan::admin::SignOnOptions(), *_admin_users, _host.suite.passwords, _session_hash,
                                                               _host.suite.entropy, _host.steady, _host.wall, _hashing->get_executor(),
                                                               _context.logger("louhi.sign_on"));
    _verifiers = std::make_unique<dannan::admin::FirstOf>(
        std::vector<dannan::admin::FirstOf::Entry>{{*_sign_on, std::string(dannan::admin::session_prefix)}, {*_admin_verifier, {}}});
  }

  // The routes every service answers alike, the page, and the console plugin's module.
  // Throws when the dashboard asked for cannot be read or is malformed.
  void add_fixed_routes() {
    _dannan_routes = std::make_unique<dannan::admin::DannanRoutes>(
        *_admin, _context.nodes(), _context.hlc(), _host.steady, _host.wall, [this] { return _program.node().votes(); }, _options.clock_offset_bound);
    _cluster_members = std::make_unique<dannan::admin::VectorSource<dannan::admin::ClusterMember>>(
        _cluster_spec, [this] { return louhi::api::admin_cluster(_dannan_routes->members(), _context.nodes().roster(), node_reports()); });
    dannan::admin::CommonOptions common;
    common.cluster_id = "louhi";
    common.node_id = dannan::identity::to_string(_self);
    common.version = louhi::kVersion;
    common.module_prefix = "/assets/";
    if (_options.dashboard) {
      const auto manifest = _options.dashboard_root / "tir-admin.json";
      try {
        common.manifest = louhi::api::admin_manifest(read_file(manifest.string()), common.module_prefix, _sign_on ? "/session" : "");
      } catch (const std::invalid_argument& bad) {
        throw std::runtime_error(manifest.string() + ": " + bad.what());
      }
      dannan::http::StaticSiteOptions site;
      site.root = _options.dashboard_root / "assets";
      // The site's own paths: the build names every file there by its content.
      site.immutable_prefix = "/";
      _plugin_module = std::make_unique<dannan::http::StaticSite>(std::move(site), _host.files);
      dannan::http::StaticSiteOptions page;
      page.root = _options.dashboard_root;
      page.immutable_prefix = common.module_prefix;
      page.spa_fallback = _options.dashboard_spa;
      _page = std::make_unique<dannan::http::StaticSite>(std::move(page), _host.files);
    }
    _admin_common = std::make_unique<dannan::admin::Common>(
        std::move(common), *_admin, _host.steady, [this] { return louhi::api::admin_readiness(_context.readiness().health(), _context.readiness().checks()); },
        [this] { return louhi::api::admin_checks(_context.readiness().checks()); }, *_cluster_members, _plugin_module.get());
  }

  // What each node last reported of itself; one that does not decode is left out.
  std::vector<louhi::model::NodeStatus> node_reports() const {
    std::vector<louhi::model::NodeStatus> out;
    for (const auto& [key, bytes] : _store.list("node/")) {
      try {
        out.push_back(louhi::model::decode_node_status(bytes));
      } catch (const louhi::model::DecodeError& bad) {
        _logger.warn("skipping record " + key + ": " + bad.what());
      }
    }
    return out;
  }
#endif

  dannan::supervise::Program& _program;
  const Options& _options;
  const Host& _host;
  dannan::Context& _context;
  const louhi::model::NodeId _self;
  const dannan::status::ScopedLogger _logger;
  Io& _io;
  std::optional<louhi::store::MemoryStore> _memory_store;
#ifdef LOUHI_WITH_DAGDA
  std::unique_ptr<louhi::store::DagdaSpace> _records_space;
  std::shared_ptr<louhi::store::DagdaStore> _dagda_store;
#endif
  louhi::store::Store& _store;
  louhi::agent::StoreDesired _desired;
  louhi::agent::StoreReports _reports;
  louhi::runtime::LinuxHostFiles _host_files;
  louhi::runtime::docker::DockerDriver _driver;
#ifdef LOUHI_WITH_LUGH
  // The token's own HTTPS to its issuer, outliving the token.
  std::unique_ptr<lugh::client::HttpsClient> _token_https;
  std::shared_ptr<lugh::client::TokenSource> _service_token;
#endif
#ifdef LOUHI_WITH_LIR
  std::unique_ptr<louhi::events::LirPublisher> _lir;
#endif
  std::unique_ptr<louhi::events::Events> _events;
  std::unique_ptr<louhi::events::EventReports> _event_reports;
  std::shared_ptr<louhi::agent::Agent> _agent;
  std::shared_ptr<louhi::node::StatusReporter> _reporter;
  std::shared_ptr<louhi::node::Settler> _settler;
  std::vector<uint64_t> _watches;
  std::optional<louhi::api::Api> _api;
#ifdef LOUHI_WITH_LUGH
  const louhi::api::NoIssuer _no_issuer{};
  std::unique_ptr<louhi::auth::LughPlugin> _lugh;
  std::unique_ptr<louhi::api::Authenticator> _authenticator;
  std::unique_ptr<louhi::api::AdminVerifier> _admin_verifier;
  const dannan::crypto::openssl::EvpHash _session_hash{dannan::crypto::algorithm::sha3_256};
  std::unique_ptr<louhi::api::AdminUsers> _admin_users;
  // Its own thread: a hash takes a core for a while, which no io thread has to give.
  std::optional<asio::thread_pool> _hashing;
  std::unique_ptr<dannan::admin::PasswordSignOn> _sign_on;
  std::unique_ptr<dannan::admin::FirstOf> _verifiers;
  // The routes go after the kit's Api, whose handlers name them.
  std::unique_ptr<louhi::api::AdminRoutes> _admin_routes;
  std::unique_ptr<louhi::api::AdminTaskRoutes> _admin_task_routes;
  std::unique_ptr<dannan::admin::DannanRoutes> _dannan_routes;
  const dannan::admin::ListSpec<dannan::admin::ClusterMember> _cluster_spec = dannan::admin::cluster_spec();
  std::unique_ptr<dannan::admin::VectorSource<dannan::admin::ClusterMember>> _cluster_members;
  std::unique_ptr<dannan::http::StaticSite> _plugin_module;
  std::unique_ptr<dannan::http::StaticSite> _page;
  std::unique_ptr<dannan::admin::Common> _admin_common;
  std::unique_ptr<dannan::admin::Api> _admin;
#endif
  std::unique_ptr<louhi::api::HttpServer> _server;
};

// What the program's threads reach Louhi's objects by, for a status line and
// for the drain: a signal may come before they are made, and the threads
// outlive them, so it is null before and after.
struct Shown {
  std::mutex mutex;
  Hosted* hosted = nullptr;
};

}  // namespace

int main(int argc, char** argv) {
  // Before the io context, so they outlive every thread that uses them.
  const dannan::contract::SteadyTimeSource steady;
  const dannan::contract::SystemWallClock wall;
  const dannan::config::ProcessEnvironment environment;
  dannan::storage::PosixFileSystem files;
  const dannan::crypto::openssl::StandardSuite crypto;
  const Host host{steady, wall, environment, files, crypto.suite()};
#ifdef LOUHI_WITH_DAGDA
  dagda::store::PosixLocalStoreFiles store_files;
#endif

  Options options;
  dannan::supervise::ProgramSpec spec;
  spec.name = "louhi-node";
  spec.prefix = "LOUHI";
  spec.version = louhi::kVersion;
  spec.default_config = LOUHI_DEFAULT_CONFIG;
  spec.settings = add_settings;
  spec.configure = [&](const dannan::config::Settings& settings, dannan::NodeConfig& node) { options = parse(settings, node); };
  spec.before_start = [&](const dannan::config::Settings&, dannan::NodeConfig& node) -> std::optional<int> {
    if (options.retire.empty()) return std::nullopt;
    return retire(options, host, node);
  };

  Io io;
  Dagda* dagda = nullptr;
#ifdef LOUHI_WITH_DAGDA
  // Made before the Dannan node starts, for its message types, and opened once
  // it has. A start that fails leaves this one unopened, which names nothing of
  // the Dannan node's as it goes.
  std::unique_ptr<dagda::Node> dagda_node;
  spec.prepare = [&](dannan::Node& node) {
    if (!options.store_dagda) return;
    dagda::NodeOptions dagda_options;
    dagda_options.state = options.state / "dagda";
    dagda_options.domain = louhi::store::louhi_domain();
    dagda_options.wall = &host.wall;
    dagda_options.files = &host.files;
    dagda_options.store_files = &store_files;
    // The records are sealed under a key derived as Dannan 0.14 did, so those
    // already written still open; it moves with Dagda 0.10.0.
    const dannan::crypto::openssl::EvpHash sha256(dannan::crypto::algorithm::sha256);
    const auto key = dannan::identity::load_cluster_key(host.files, options.key, sha256,
                                                        std::make_shared<const dannan::crypto::openssl::EvpHkdf>(dannan::crypto::algorithm::sha256),
                                                        dannan::identity::cluster_key_v1);
    node.context().logger("louhi.store").warn("the records in " + dagda_options.state.string() + " are sealed under a version 1 cluster key derivation");
    const dagda::domain::WrapSuite wrap{host.suite.exchange, host.suite.kdf, host.suite.frames, host.suite.entropy, host.suite.verifier, host.suite.hash};
    // Louhi writes no objects yet, so no DATA backend: a node with none
    // serves register spaces (Dagda 0.5.0, proven 2026-11-24).
    dagda_node = std::make_unique<dagda::Node>(node.context(), wrap, louhi::store::louhi_storage_key(key), std::move(dagda_options), dagda::Node::OpenLater{});
    dagda = dagda_node.get();
  };
#endif

  std::unique_ptr<Hosted> hosted;
  return dannan::supervise::run_node_program(argc, argv, host.suite, std::move(spec), [&](dannan::supervise::Program& program) {
    const auto shown = std::make_shared<Shown>();
    // First, so that a start that fails part way is undone too. Dagda's node
    // goes after what uses it and before Dannan's, which it names.
    program.on_exit([&, shown] {
      {
        std::lock_guard lock(shown->mutex);
        shown->hosted = nullptr;
      }
      io.end();
      hosted.reset();
#ifdef LOUHI_WITH_DAGDA
      dagda_node.reset();
#endif
      dannan::json::object line;
      line["event"] = "stopped";
      program.say(line);
    });
    program.on_stop([&] {
      if (hosted) hosted->stop();
    });
    program.on_drain([shown](dannan::contract::Deadline, std::function<void()> done) {
      {
        std::lock_guard lock(shown->mutex);
        if (shown->hosted) return shown->hosted->drain(std::move(done));
      }
      done();
    });
    program.on_status([shown](dannan::json::object& line) {
      std::lock_guard lock(shown->mutex);
      if (shown->hosted) shown->hosted->describe(line);
    });
#ifdef LOUHI_WITH_DAGDA
    // On the main thread: it waits on the disk.
    if (dagda_node) dagda_node->open_store();
#endif
    io.start(4);
    hosted = std::make_unique<Hosted>(program, options, host, io, dagda);
    {
      std::lock_guard lock(shown->mutex);
      shown->hosted = hosted.get();
    }
    hosted->start();
  });
}
