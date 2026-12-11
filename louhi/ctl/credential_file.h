//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "louhi/ctl/ctl.h"

// The files louhi-ctl keeps, on disk: the one place outside its main() that
// touches them.
namespace louhi::ctl {

// The file at a path, replaced by Dannan's durable_replace_file and then made
// owner-only (0600). Read with a bound of 64 KiB.
class DiskCredentialFile final : public CredentialFile {
 public:
  explicit DiskCredentialFile(std::filesystem::path path) : _path(std::move(path)) {}
  std::optional<std::string> read() override;
  void write(std::string_view text) override;
  void remove() override;
  bool owner_only() override;

 private:
  const std::filesystem::path _path;
};

}  // namespace louhi::ctl
