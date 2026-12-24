//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/ctl/credential_file.h"

#include <cstdint>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <system_error>

#include "dannan/identity/durable_file.h"

namespace louhi::ctl {

namespace {

// The credentials file is a few hundred bytes; it is read with a bound all
// the same.
constexpr std::uintmax_t most_credentials_bytes = 64 * 1024;

}  // namespace

std::optional<std::string> DiskCredentialFile::read() {
  std::error_code ec;
  if (!std::filesystem::exists(_path, ec)) return std::nullopt;
  const auto size = std::filesystem::file_size(_path, ec);
  if (ec) throw std::runtime_error("cannot read " + _path.string());
  if (size > most_credentials_bytes) throw std::runtime_error(_path.string() + " is too large to be credentials");
  std::ifstream in(_path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot read " + _path.string());
  return std::string(std::istreambuf_iterator<char>(in), {});
}

void DiskCredentialFile::write(std::string_view text) {
  dannan::identity::durable_replace_file(_path, text, _files);
  // Bearer credentials: owner-only whatever mode the replacement was made
  // with.
  std::filesystem::permissions(_path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
}

void DiskCredentialFile::remove() { std::filesystem::remove(_path); }

bool DiskCredentialFile::owner_only() {
  using std::filesystem::perms;
  std::error_code ec;
  const auto status = std::filesystem::status(_path, ec);
  if (ec) return false;
  return (status.permissions() & (perms::group_all | perms::others_all)) == perms::none;
}

}  // namespace louhi::ctl
