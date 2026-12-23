//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// IpHost and NftFirewall on a real kernel (design, "A task's network
// namespace"): two tasks attached to one node reach each other where a rule
// allows it and nowhere else, the node itself included, and nothing is left
// once they are detached.
//
// It changes the network it runs in, so it runs only as root in a network
// namespace of its own, which stands for the node, and skips otherwise:
//
//   unshare --net build/louhi_tests --gtest_filter='NetKernel.*'

#include <arpa/inet.h>
#include <fcntl.h>
#include <gtest/gtest.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/io_context.hpp>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <string>
#include <thread>

#include "dannan/supervise/command.h"
#include "louhi/net/firewall.h"
#include "louhi/net/host.h"

namespace louhi::net {
namespace {

namespace asio = boost::asio;
namespace contract = dannan::contract;
namespace supervise = dannan::supervise;
using namespace std::chrono_literals;

const std::string node_address = "10.77.9.1";

bool own_network() {
  std::error_code failed;
  const auto mine = std::filesystem::read_symlink("/proc/self/ns/net", failed);
  if (failed) return false;
  const auto first = std::filesystem::read_symlink("/proc/1/ns/net", failed);
  return !failed && mine != first && ::geteuid() == 0;
}

// A process that only holds a network namespace, as a task's sandbox does.
class Sandbox {
 public:
  Sandbox() {
    int ready[2];
    if (::pipe(ready) != 0) return;
    _pid = ::fork();
    if (_pid == 0) {
      ::prctl(PR_SET_PDEATHSIG, SIGKILL);
      const char made = ::unshare(CLONE_NEWNET) == 0 ? 1 : 0;
      if (::write(ready[1], &made, 1) != 1 || !made) ::_exit(1);
      for (;;) ::pause();
    }
    char made = 0;
    _ok = _pid > 0 && ::read(ready[0], &made, 1) == 1 && made == 1;
    ::close(ready[0]);
    ::close(ready[1]);
  }
  ~Sandbox() {
    if (_pid <= 0) return;
    ::kill(_pid, SIGKILL);
    ::waitpid(_pid, nullptr, 0);
  }
  Sandbox(const Sandbox&) = delete;
  Sandbox& operator=(const Sandbox&) = delete;
  bool ok() const { return _ok; }
  int pid() const { return _pid; }

 private:
  pid_t _pid = -1;
  bool _ok = false;
};

// A TCP socket in the namespace of `pid`, or in the node's for 0. A socket
// stays in the namespace it was made in.
int socket_in(int pid) {
  int out = -1;
  std::thread([&] {
    if (pid != 0) {
      const int ns = ::open(("/proc/" + std::to_string(pid) + "/ns/net").c_str(), O_RDONLY | O_CLOEXEC);
      const bool entered = ns >= 0 && ::setns(ns, CLONE_NEWNET) == 0;
      if (ns >= 0) ::close(ns);
      if (!entered) return;
    }
    out = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  }).join();
  return out;
}

sockaddr_in at(const std::string& address, uint16_t port) {
  sockaddr_in out{};
  out.sin_family = AF_INET;
  out.sin_port = htons(port);
  ::inet_pton(AF_INET, address.c_str(), &out.sin_addr);
  return out;
}

struct Listener {
  int fd;
  Listener(int pid, uint16_t port) : fd(socket_in(pid)) {
    const auto where = at("0.0.0.0", port);
    if (fd >= 0 && (::bind(fd, reinterpret_cast<const sockaddr*>(&where), sizeof where) != 0 || ::listen(fd, 8) != 0)) {
      ::close(fd);
      fd = -1;
    }
  }
  ~Listener() {
    if (fd >= 0) ::close(fd);
  }
  Listener(const Listener&) = delete;
  Listener& operator=(const Listener&) = delete;
};

// "connected", "silent" (no answer in `wait`, as a dropped packet gives), or
// the error's words.
std::string reach(int from, const std::string& address, uint16_t port, std::chrono::milliseconds wait) {
  const int fd = socket_in(from);
  if (fd < 0) return "no socket";
  const auto where = at(address, port);
  std::string out = "connected";
  if (::connect(fd, reinterpret_cast<const sockaddr*>(&where), sizeof where) != 0) {
    pollfd ready{fd, POLLOUT, 0};
    int error = errno;
    if (error == EINPROGRESS) {
      if (::poll(&ready, 1, static_cast<int>(wait.count())) == 0) {
        ::close(fd);
        return "silent";
      }
      socklen_t size = sizeof error;
      ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size);
    }
    if (error != 0) out = std::strerror(error);
  }
  ::close(fd);
  return out;
}

model::SecurityRule tcp(uint16_t port, std::string cidr) {
  model::SecurityRule r;
  r.protocol = model::RuleProtocol::tcp;
  r.port_from = r.port_to = port;
  r.cidr = std::move(cidr);
  return r;
}

model::TaskId task(uint8_t first) {
  model::TaskId id;
  for (size_t i = 0; i < id.bytes.size(); ++i) id.bytes[i] = static_cast<uint8_t>(first + i);
  return id;
}

struct NetKernel : ::testing::Test {
  asio::io_context io;
  asio::executor_work_guard<asio::io_context::executor_type> work = asio::make_work_guard(io);
  std::thread thread{[this] { io.run(); }};
  supervise::ProcessCommands commands{io};
  IpHost host{commands};
  NftFirewall firewall{commands};

  ~NetKernel() override {
    commands.stop();
    work.reset();
    thread.join();
  }

  contract::Outcome<> attach(const std::string& name, const Sandbox& sandbox, const std::string& address) {
    TaskLink link;
    link.host = name;
    link.sandbox_pid = sandbox.pid();
    link.address = address + "/24";
    return wait([&](auto done) { host.attach(link, 10s, io.get_executor(), std::move(done)); });
  }
  contract::Outcome<> allow(const std::string& name, std::vector<model::SecurityRule> ingress, std::vector<model::SecurityRule> egress) {
    model::SecurityGroup group;
    group.ingress = std::move(ingress);
    group.egress = std::move(egress);
    const auto script = render(resolve(name, {group}, {}));
    return wait([&](auto done) { firewall.apply(script, 10s, io.get_executor(), std::move(done)); });
  }
  int run(std::vector<std::string> argv) {
    supervise::Invocation invocation;
    invocation.argv = std::move(argv);
    std::promise<supervise::CommandOutcome> answer;
    commands.run(std::move(invocation), 10s, io.get_executor(), [&answer](supervise::CommandOutcome got) { answer.set_value(std::move(got)); });
    const auto got = answer.get_future().get();
    return got.ok() ? got.value.exit_code : -1;
  }
  template <class Call>
  contract::Outcome<> wait(Call call) {
    std::promise<contract::Outcome<>> answer;
    call([&answer](contract::Outcome<> got) { answer.set_value(std::move(got)); });
    return answer.get_future().get();
  }
};

TEST_F(NetKernel, TasksReachWhatARuleAllowsAndNothingElseTheirNodeIncluded) {
  if (!own_network()) GTEST_SKIP() << "runs only as root in a network namespace of its own (unshare --net)";
  // The node: an address of its own, and forwarding, as Docker sets it.
  ASSERT_EQ(run({"ip", "link", "set", "lo", "up"}), 0);
  ASSERT_EQ(run({"ip", "address", "add", node_address + "/32", "dev", "lo"}), 0);
  std::ofstream("/proc/sys/net/ipv4/ip_forward") << "1";

  Sandbox client;
  Sandbox server;
  ASSERT_TRUE(client.ok() && server.ok());
  const std::string client_link = host_interface(task(0x10));
  const std::string server_link = host_interface(task(0x60));
  const auto one = attach(client_link, client, "10.77.1.5");
  ASSERT_TRUE(one.ok()) << one.message;
  const auto two = attach(server_link, server, "10.77.1.6");
  ASSERT_TRUE(two.ok()) << two.message;

  Listener allowed(server.pid(), 80);
  Listener refused(server.pid(), 81);
  Listener on_node(0, 90);
  Listener on_node_refused(0, 91);
  ASSERT_TRUE(allowed.fd >= 0 && refused.fd >= 0 && on_node.fd >= 0 && on_node_refused.fd >= 0);

  // With no rules yet, every path is there: a silence below is the firewall's.
  EXPECT_EQ(reach(client.pid(), "10.77.1.6", 81, 5s), "connected");
  EXPECT_EQ(reach(client.pid(), node_address, 91, 5s), "connected");
  EXPECT_EQ(reach(0, "10.77.1.6", 81, 5s), "connected");

  const auto client_rules = allow(client_link, {}, {tcp(80, "10.77.1.0/24"), tcp(81, "10.77.1.0/24"), tcp(90, node_address + "/32")});
  ASSERT_TRUE(client_rules.ok()) << client_rules.message;
  const auto server_rules = allow(server_link, {tcp(80, "0.0.0.0/0")}, {});
  ASSERT_TRUE(server_rules.ok()) << server_rules.message;

  EXPECT_EQ(reach(client.pid(), "10.77.1.6", 80, 5s), "connected") << "both tasks' groups allow it";
  EXPECT_EQ(reach(client.pid(), "10.77.1.6", 81, 1500ms), "silent") << "the server's group does not";
  EXPECT_EQ(reach(server.pid(), "10.77.1.5", 80, 1500ms), "silent") << "the server's group allows nothing out";
  EXPECT_EQ(reach(client.pid(), node_address, 90, 5s), "connected") << "the node, where a rule allows it";
  EXPECT_EQ(reach(client.pid(), node_address, 91, 1500ms), "silent") << "the node, where none does";
  EXPECT_EQ(reach(0, "10.77.1.6", 80, 5s), "connected") << "from the node, where a rule allows it";
  EXPECT_EQ(reach(0, "10.77.1.6", 81, 1500ms), "silent") << "from the node, where none does";

  for (const auto& name : {client_link, server_link}) {
    const auto table = table_name(name);
    EXPECT_EQ(run({"nft", "list", "table", "inet", table}), 0);
    EXPECT_TRUE(wait([&](auto done) { firewall.remove(table, 10s, io.get_executor(), std::move(done)); }).ok());
    EXPECT_NE(run({"nft", "list", "table", "inet", table}), 0) << "the table is gone";
    EXPECT_NE(::if_nametoindex(name.c_str()), 0u);
    for (int i = 0; i < 2; ++i) {
      const auto gone = wait([&](auto done) { host.detach(name, 10s, io.get_executor(), std::move(done)); });
      EXPECT_TRUE(gone.ok()) << "the second time there is nothing to remove: " << gone.message;
    }
    EXPECT_EQ(::if_nametoindex(name.c_str()), 0u) << "the pair is gone";
  }
}

}  // namespace
}  // namespace louhi::net
