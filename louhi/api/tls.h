//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include "dannan/crypto/relaxation.h"
#include "dannan/crypto/suite.h"
#include "dannan/listen/certificates.h"
#include "dannan/status/log.h"

// The TLS lists Louhi's roots offer: the Suite's first, and after them what a
// peer without the post-quantum algorithms can still use, each under a
// Relaxation that WARNs at every use and that the operator may refuse.
namespace louhi::api {

// The API's listener. With `groups` refused the Suite's groups are offered
// alone; with `certificate` refused a listener whose certificate is classical
// is not built.
dannan::listen::TlsTuning listener_tuning(const dannan::crypto::Suite& suite, dannan::status::ScopedLogger logger, dannan::crypto::Relaxation groups,
                                          dannan::crypto::Relaxation certificate);

// A call Louhi makes, to an issuer or a node's API. With `peer` refused a
// server whose certificate is classical is not spoken to.
dannan::listen::TlsTuning outbound_tuning(const dannan::crypto::Suite& suite, dannan::status::ScopedLogger logger, dannan::crypto::Relaxation groups,
                                          dannan::crypto::Relaxation peer);

}  // namespace louhi::api
