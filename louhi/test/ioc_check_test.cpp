//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

// Inversion of control, enforced: outside the composition roots and the
// adapters nothing in Louhi names a clock, the environment, a thread, a
// process, a file write, randomness, a concrete sink or a lock that is not
// Dannan's, or makes one of Louhi's own adapters. The library and the tools are read; the tests and fuzz targets are
// not. Comments and string literals are blanked first, so only code is judged.
// Asio's timers are not forbidden: each belongs to the executor its owner was
// handed.

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct Rule {
  std::string what;
  std::regex forbidden;
  // Code the rule must catch, and code like it that it must not.
  std::vector<std::string> caught;
  std::vector<std::string> allowed;
};

const std::vector<Rule>& rules() {
  static const std::vector<Rule> all = {
      {"a clock",
       std::regex(R"(\b(\w+_clock|Clock)::now\s*\(|\bstd::time\s*\(|\b(steady_time_source|system_wall_clock|SteadyTimeSource|SystemWallClock)\b)"),
       {"std::chrono::steady_clock::now()", "Clock::now() + deadline", "std::time(nullptr)", "dannan::contract::SteadyTimeSource steady;",
        "dannan::contract::SystemWallClock wall;"},
       {"_time.now()", "_time->now()", "const dannan::contract::TimeSource& time"}},
      {"the environment",
       std::regex(R"(\bstd::getenv\b|::getenv\b|\b(secure_getenv|setenv|process_environment|gethostname)\b)"),
       {"std::getenv(\"HOME\")", "::getenv(\"HOME\")", "gethostname(name, size)"},
       {"const Getenv& getenv", "getenv(\"HOME\")", "env.getenv"}},
      {"a thread",
       std::regex(R"(\bstd::j?thread\b|\bstd::async\b|\bthread_pool\b)"),
       {"std::thread runner", "std::jthread runner", "boost::asio::thread_pool pool"},
       {"std::this_thread::get_id()", "DANNAN_GUARDED_BY(_mutex)"}},
      {"a process",
       std::regex(R"(\bposix_spawnp?\s*\(|\b(execv|execve|execvp|execl|execlp|popen|vfork)\s*\(|(^|[^\w.>])(fork|system)\s*\()"),
       {"::posix_spawn(&pid, path)", "execve(path, argv, env)", "if (fork() == 0)", "std::system(command)"},
       {"executor(done)", "_git.fork()", "file_system(x)"}},
      {"a file write",
       std::regex(R"(\bstd::(ofstream|fstream)\b|\bfopen\s*\(|\bdurable_replace_file\b|)"
                  R"(\b(filesystem|fs)::(rename|remove|remove_all|create_\w+|copy|copy_file|permissions|resize_file)\s*\(|)"
                  R"((^|[^\w.>:])::(open|openat|creat|write|unlink|unlinkat|rename|link|symlink|mkdir|mkdirat|chmod|chown|fsync|ftruncate)\s*\()"),
       {"std::ofstream(path)", "std::filesystem::remove(path)", "fs::create_directories(path)", "::write(fd, data, size)", "(::open(path, flags))"},
       {"asio::write(socket, buffer)", "std::ifstream in(path)", "_file->write(text)", "DiskCredentialFile::write(text)"}},
      {"randomness",
       std::regex(R"(\bRAND_(priv_)?bytes\b|\bstd::random_device\b|\bgetrandom\b)"),
       {"RAND_bytes(out, 32)", "std::random_device seed"},
       {"model::TaskId::random()"}},
      {"a concrete sink",
       std::regex(R"(\b(console_sink|ConsoleSink|JsonSink)\b|\bstd::(cout|cerr|clog)\b)"),
       {"dannan::status::console_sink(format, level)", "std::cerr << why"},
       {"dannan::status::ScopedLogger log", "*env.err << why"}},
      {"the making of a concrete adapter",
       std::regex(R"(\bmake_(shared|unique)<[\w:]*\b(LocalHttp|DockerDriver|LinuxHostFiles|DiskCredentialFile|ProcessCommands)>|)"
                  R"(\b(LocalHttp|DockerDriver|LinuxHostFiles|DiskCredentialFile|ProcessCommands)\s+\w+\s*[({;])"),
       {"std::make_shared<docker::LocalHttp>(io, path)", "LinuxHostFiles files(root);", "ctl::DiskCredentialFile file{path};",
        "dannan::supervise::ProcessCommands commands(io);"},
       {"std::shared_ptr<LocalHttp> http", "class LocalHttp {", "class LinuxHostFiles final : public HostFiles {", "LocalHttp::LocalHttp(", "LocalHttp& http"}},
      {"a lock the thread-safety analysis cannot see",
       std::regex(R"(\bstd::((recursive_|shared_|timed_)?mutex|lock_guard|unique_lock|scoped_lock|shared_lock|condition_variable\w*)\b)"),
       {"std::mutex _mutex;", "std::lock_guard<std::mutex> lock(_mutex);", "std::condition_variable _changed;"},
       {"dannan::contract::Mutex _mutex;", "dannan::contract::Lock lock(_mutex);"}},
  };
  return all;
}

// Each names the real thing so nothing else does. An entry is one file and
// why; add one only with the adapter it is for.
const std::map<std::string, std::string>& exempt() {
  static const std::map<std::string, std::string> all = {
      {"tools/louhi_node.cpp", "the node's composition root"},
      {"tools/louhi_ctl.cpp", "louhi-ctl's composition root"},
      {"louhi/ctl/credential_file.cpp", "louhi-ctl's files on disk"},
      {"louhi/runtime/host_files.cpp", "the node's directories a task may see"},
  };
  return all;
}

// `text` with comments and the insides of string and character literals
// blanked, every line break kept. Raw strings are handled; a ' between digits
// is a separator, not a literal.
std::string code_of(std::string_view text) {
  std::string out(text);
  const auto blank = [&out](size_t from, size_t to) {
    for (size_t i = from; i < to && i < out.size(); ++i) {
      if (out[i] != '\n') out[i] = ' ';
    }
  };
  const auto end_at = [&text](size_t found, size_t length) { return found == std::string_view::npos ? text.size() : found + length; };
  const auto word = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
  size_t i = 0;
  while (i < text.size()) {
    if (text.substr(i, 2) == "//") {
      const size_t end = end_at(text.find('\n', i), 0);
      blank(i, end);
      i = end;
    } else if (text.substr(i, 2) == "/*") {
      const size_t end = end_at(text.find("*/", i + 2), 2);
      blank(i, end);
      i = end;
    } else if (text.substr(i, 2) == "R\"" && (i == 0 || !word(text[i - 1]))) {
      const size_t open = text.find('(', i);
      if (open == std::string_view::npos) break;
      const std::string close = ")" + std::string(text.substr(i + 2, open - i - 2)) + "\"";
      const size_t end = end_at(text.find(close, open), close.size());
      blank(i + 2, end - 1);
      i = end;
    } else if (text[i] == '"' || (text[i] == '\'' && (i == 0 || !word(text[i - 1])))) {
      size_t end = i + 1;
      while (end < text.size() && text[end] != text[i]) end += text[end] == '\\' ? 2 : 1;
      blank(i + 1, end);
      i = end + 1;
    } else {
      ++i;
    }
  }
  return out;
}

// The sources read, as paths from the repository's root: every .h and .cpp of
// the library and the tools but the tests' and the fuzz targets'.
std::vector<std::string> sources(const std::filesystem::path& root) {
  std::vector<std::string> out;
  for (const char* top : {"louhi", "tools"}) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root / top)) {
      const auto extension = entry.path().extension();
      if (!entry.is_regular_file() || (extension != ".h" && extension != ".cpp")) continue;
      const std::string path = entry.path().lexically_relative(root).generic_string();
      if (path.rfind("louhi/test/", 0) != 0 && path.rfind("louhi/fuzz/", 0) != 0) out.push_back(path);
    }
  }
  return out;
}

// Every line of `code` a rule forbids, as "LINE: what: text".
std::vector<std::string> broken(const std::string& code) {
  std::vector<std::string> out;
  std::istringstream lines(code);
  std::string line;
  for (int number = 1; std::getline(lines, line); ++number) {
    for (const auto& rule : rules()) {
      if (std::regex_search(line, rule.forbidden)) out.push_back(std::to_string(number) + ": " + rule.what + ": " + line);
    }
  }
  return out;
}

std::string read(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  EXPECT_TRUE(in) << path;
  return std::string(std::istreambuf_iterator<char>(in), {});
}

}  // namespace

TEST(IocCheck, EachRuleCatchesWhatItForbidsAndNothingLikeIt) {
  for (const auto& rule : rules()) {
    for (const auto& code : rule.caught) EXPECT_TRUE(std::regex_search(code, rule.forbidden)) << rule.what << ": " << code;
    for (const auto& code : rule.allowed) EXPECT_FALSE(std::regex_search(code, rule.forbidden)) << rule.what << ": " << code;
  }
}

TEST(IocCheck, OnlyCodeIsJudged) {
  const auto blanks = [](size_t count) { return std::string(count, ' '); };
  EXPECT_EQ(code_of("a;// fork()\nb;"), "a;" + blanks(9) + "\nb;");
  EXPECT_EQ(code_of("a;/* x\ny */b;"), "a;" + blanks(4) + "\n" + blanks(4) + "b;");
  EXPECT_EQ(code_of("f(\"a // \\\" b\"); g();"), "f(\"" + blanks(9) + "\"); g();") << "an escaped quote does not end a literal";
  EXPECT_EQ(code_of("n = 1'000; m = '\"'; h();"), "n = 1'000; m = ' '; h();") << "a digit separator starts none";
  EXPECT_EQ(code_of("r = R\"x(fork() \")x\"; h();"), "r = R\"" + blanks(12) + "\"; h();");
}

TEST(IocCheck, OnlyTheRootsAndTheAdaptersNameTheWorld) {
  const std::filesystem::path root(LOUHI_SOURCE_DIR);
  const auto read_here = sources(root);
  ASSERT_GT(read_here.size(), 50u) << "Louhi's sources are not at " << root;
  std::string report;
  for (const auto& path : read_here) {
    if (exempt().count(path) != 0) continue;
    for (const auto& line : broken(code_of(read(root / path)))) report += path + ":" + line + "\n";
  }
  EXPECT_TRUE(report.empty()) << "take these through a constructor instead:\n" << report;
}

// An exemption for a file that is gone, or that no longer needs one, would
// let the next thing written there through unseen.
TEST(IocCheck, EveryExemptionIsStillNeeded) {
  const std::filesystem::path root(LOUHI_SOURCE_DIR);
  for (const auto& [path, why] : exempt()) EXPECT_FALSE(broken(code_of(read(root / path))).empty()) << path << " (" << why << ")";
}
