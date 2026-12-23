//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/net/firewall.h"

#include <boost/asio/ip/address_v4.hpp>
#include <optional>
#include <stdexcept>

namespace louhi::net {

namespace {

constexpr size_t max_interface = 15;

void require_interface(const std::string& interface) {
  bool ok = !interface.empty() && interface.size() <= max_interface;
  for (const char c : interface) ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-');
  if (!ok) throw std::invalid_argument("an interface name is 1 to 15 of lowercase letters, digits and '-'");
}

std::string member_range(const std::string& address) {
  boost::system::error_code failed;
  const auto parsed = boost::asio::ip::make_address_v4(address, failed);
  // One spelling, as a range's: what is printed back is what was given.
  if (failed || parsed.to_string() != address) throw std::invalid_argument("a group member is not an IPv4 address");
  return address + "/32";
}

std::vector<ResolvedRule> resolve_rules(const std::vector<model::SecurityRule>& rules, const std::map<std::string, std::vector<std::string>>& members) {
  std::vector<ResolvedRule> out;
  for (const auto& rule : rules) {
    ResolvedRule resolved{rule.protocol, rule.port_from, rule.port_to, {}};
    if (!rule.cidr.empty()) {
      resolved.peers.push_back(rule.cidr);
    } else {
      const auto found = members.find(rule.group);
      if (found == members.end()) throw std::invalid_argument("a rule names a group whose members are not given");
      for (const auto& address : found->second) resolved.peers.push_back(member_range(address));
    }
    if (!resolved.peers.empty()) out.push_back(std::move(resolved));
  }
  return out;
}

std::string match(const ResolvedRule& rule) {
  std::string out;
  switch (rule.protocol) {
    case model::RuleProtocol::tcp:
    case model::RuleProtocol::udp: {
      out = rule.protocol == model::RuleProtocol::tcp ? " tcp dport " : " udp dport ";
      out += std::to_string(rule.port_from);
      if (rule.port_to != rule.port_from) out += "-" + std::to_string(rule.port_to);
      break;
    }
    case model::RuleProtocol::icmp:
      out = " meta l4proto icmp";
      break;
    case model::RuleProtocol::any:
      break;
  }
  return out;
}

void direction(std::string& out, const std::string& side, const std::string& interface, const std::string& address, const std::vector<ResolvedRule>& rules) {
  const std::string head = "    " + side + " \"" + interface + "\"";
  out += head + " ct state established,related accept\n";
  out += head + " ct state invalid drop\n";
  for (const auto& rule : rules) {
    out += head + " ip " + address + " {";
    for (size_t i = 0; i < rule.peers.size(); ++i) out += (i ? ", " : " ") + rule.peers[i];
    out += " }" + match(rule) + " accept\n";
  }
  out += head + " drop\n";
}

}  // namespace

InterfacePolicy resolve(const std::string& interface, const std::vector<model::SecurityGroup>& groups,
                        const std::map<std::string, std::vector<std::string>>& members) {
  require_interface(interface);
  InterfacePolicy policy;
  policy.interface = interface;
  for (const auto& group : groups) {
    for (auto& rule : resolve_rules(group.ingress, members)) policy.ingress.push_back(std::move(rule));
    for (auto& rule : resolve_rules(group.egress, members)) policy.egress.push_back(std::move(rule));
  }
  return policy;
}

std::string table_name(const std::string& interface) {
  require_interface(interface);
  std::string name = "louhi_" + interface;
  for (auto& c : name)
    if (c == '-') c = '_';
  return name;
}

namespace {

void run_nft(dannan::supervise::Commands& commands, std::string script, dannan::contract::Deadline deadline, dannan::contract::Executor executor,
             dannan::contract::Done<dannan::contract::Outcome<>> done) {
  using Outcome = dannan::contract::Outcome<>;
  dannan::supervise::Invocation nft;
  nft.argv = {"nft", "-f", "-"};
  nft.input = std::move(script);
  commands.run(std::move(nft), deadline, std::move(executor), [done = std::move(done)](dannan::supervise::CommandOutcome got) {
    if (!got.ok()) return done(Outcome::from(got));
    if (got.value.exit_code != 0) return done(Outcome::failure(dannan::contract::Fault::refused, "nft refused the ruleset: " + got.value.output));
    done(Outcome::success());
  });
}

}  // namespace

void NftFirewall::apply(std::string script, dannan::contract::Deadline deadline, dannan::contract::Executor executor,
                        dannan::contract::Done<dannan::contract::Outcome<>> done) {
  run_nft(_commands, std::move(script), deadline, std::move(executor), std::move(done));
}

void NftFirewall::remove(std::string table, dannan::contract::Deadline deadline, dannan::contract::Executor executor,
                         dannan::contract::Done<dannan::contract::Outcome<>> done) {
  bool ok = table.rfind("louhi_", 0) == 0 && table.size() <= 6 + 15;
  for (const char c : table) ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
  if (!ok) throw std::invalid_argument("a table to remove is one of table_name()'s making");
  run_nft(_commands, "add table inet " + table + "\ndelete table inet " + table + "\n", deadline, std::move(executor), std::move(done));
}

std::string render(const InterfacePolicy& policy) {
  const std::string table = "inet " + table_name(policy.interface);
  std::string out;
  out += "add table " + table + "\n";
  out += "delete table " + table + "\n";
  out += "table " + table + " {\n";
  // The task's packets to and from others are forwarded; those to and from its
  // own node are input and output, and pass no forward chain.
  const auto chain = [&](const std::string& hook, bool into, bool out_of) {
    out += "  chain " + hook + " {\n";
    out += "    type filter hook " + hook + " priority filter; policy accept;\n";
    // Into the task: what the host sends out of its interface.
    if (into) direction(out, "oifname", policy.interface, "saddr", policy.ingress);
    // Out of it: what the host receives on its interface.
    if (out_of) direction(out, "iifname", policy.interface, "daddr", policy.egress);
    out += "  }\n";
  };
  chain("forward", true, true);
  chain("output", true, false);
  chain("input", false, true);
  out += "}\n";
  return out;
}

}  // namespace louhi::net
