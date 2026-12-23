//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include <gtest/gtest.h>

#include <memory>

#include "dannan/crypto/openssl/standard.h"
#include "dannan/status/log.h"
#include "louhi/api/tls.h"

using namespace louhi;
using dannan::crypto::Relaxation;

namespace {

struct ApiTls : ::testing::Test {
  const dannan::crypto::openssl::StandardSuite standard;
  const dannan::crypto::Suite& suite = standard.suite();
  const dannan::status::ScopedLogger logger{std::make_shared<dannan::status::NullSink>(), "tls"};
};

}  // namespace

// The hybrid comes first, so every peer that has it uses it.
TEST_F(ApiTls, TheSuitesListsComeFirstAndTheClassicalAfter) {
  for (const auto& tuning : {api::listener_tuning(suite, logger, {"api.groups", "curves"}, {"api.certificate", "ECDSA"}),
                             api::outbound_tuning(suite, logger, {"outbound.groups", "curves"}, {"outbound.peer", "ECDSA"})}) {
    EXPECT_EQ(tuning.groups.rfind(suite.tls.groups + ":", 0), 0u) << tuning.groups;
    EXPECT_NE(tuning.groups.find("X25519:P-256"), std::string::npos) << tuning.groups;
    EXPECT_EQ(tuning.signature_algorithms.rfind(suite.tls.signature_algorithms + ":", 0), 0u) << tuning.signature_algorithms;
    EXPECT_TRUE(tuning.classical.logger) << "every classical use is WARNed";
  }
}

TEST_F(ApiTls, RefusedGroupsLeaveTheSuitesAlone) {
  EXPECT_EQ(api::listener_tuning(suite, logger, {"api.groups", "curves", true}, {"api.certificate", "ECDSA"}).groups, suite.tls.groups);
  EXPECT_EQ(api::outbound_tuning(suite, logger, {"outbound.groups", "curves", true}, {"outbound.peer", "ECDSA"}).groups, suite.tls.groups);
}

// No list offers RSA, whatever the Relaxations admit.
TEST_F(ApiTls, NoRsaIsOffered) {
  const auto tuning = api::outbound_tuning(suite, logger, {"outbound.groups", "curves"}, {"outbound.peer", "ECDSA"});
  EXPECT_EQ(tuning.signature_algorithms.find("rsa_"), std::string::npos) << tuning.signature_algorithms;
}
