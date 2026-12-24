//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/api/tls.h"

#include <utility>

namespace louhi::api {

namespace {

dannan::listen::TlsTuning tuning(const dannan::crypto::Suite& suite, dannan::status::ScopedLogger logger, dannan::crypto::Relaxation groups) {
  dannan::listen::TlsTuning out;
  out.groups = suite.tls.groups;
  // A tuple of their own: within one, a server takes the key share the caller
  // sent and never asks for the hybrid.
  if (!groups.refuse) out.groups += "/X25519:P-256";
  // Offered even when refused: the peer's certificate is then refused by name
  // and logged, rather than the handshake failing unexplained.
  out.signature_algorithms = suite.tls.signature_algorithms + ":ecdsa_secp256r1_sha256:ecdsa_secp384r1_sha384:ed25519";
  out.classical.logger.emplace(std::move(logger));
  out.classical.groups = std::move(groups);
  return out;
}

}  // namespace

dannan::listen::TlsTuning listener_tuning(const dannan::crypto::Suite& suite, dannan::status::ScopedLogger logger, dannan::crypto::Relaxation groups,
                                          dannan::crypto::Relaxation certificate) {
  auto out = tuning(suite, std::move(logger), std::move(groups));
  out.classical.certificate = std::move(certificate);
  return out;
}

dannan::listen::TlsTuning outbound_tuning(const dannan::crypto::Suite& suite, dannan::status::ScopedLogger logger, dannan::crypto::Relaxation groups,
                                          dannan::crypto::Relaxation peer) {
  auto out = tuning(suite, std::move(logger), std::move(groups));
  out.classical.peer = std::move(peer);
  return out;
}

}  // namespace louhi::api
