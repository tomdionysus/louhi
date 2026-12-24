//
// Louhi - The Distributed Compute Layer
//
// Copyright (C) 2026 Tom Cully <mail@tomcully.com>
// Licensed under the GNU GPLv3 - see <https://www.gnu.org/licenses/gpl-3.0.html>
//

#include "louhi/node/reporter.h"

#include <utility>

#include "louhi/model/codec.h"
#include "louhi/model/keys.h"
#include "louhi/store/replace.h"

namespace louhi::node {

StatusReporter::StatusReporter(runtime::Driver& driver, const agent::Desired& desired, store::Store& store, Facts fixed, agent::Clock clock,
                               runtime::Executor executor, dannan::status::ScopedLogger logger, Publish publish, PushCheck push, Options options)
    : _driver(driver),
      _desired(desired),
      _store(store),
      _fixed(std::move(fixed)),
      _clock(std::move(clock)),
      _executor(std::move(executor)),
      _logger(std::move(logger)),
      _publish(std::move(publish)),
      _push(std::move(push)),
      _options(options) {}

void StatusReporter::start() { ask(); }

void StatusReporter::stop() {
  dannan::contract::Lock lock(_mutex);
  _stopped = true;
}

std::optional<model::NodeStatus> StatusReporter::last() const {
  dannan::contract::Lock lock(_mutex);
  return _last;
}

void StatusReporter::ask() {
  // Under the lock, so stop() returning means the driver is not being called;
  // the driver posts its answer and never gives it inline.
  dannan::contract::Lock lock(_mutex);
  if (_stopped) return;
  _driver.describe(_options.describe_deadline, _executor,
                   [self = shared_from_this()](runtime::Result<runtime::RuntimeInfo> answer) { self->answered(std::move(answer)); });
}

void StatusReporter::answered(runtime::Result<runtime::RuntimeInfo> answer) {
  dannan::contract::Lock lock(_mutex);
  if (_stopped) return;
  Facts facts = _fixed;
  facts.store_whole = _store.ready();
  if (answer.ok()) {
    facts.runtime = answer.value();
  } else {
    facts.runtime_error = answer.error().message;
  }
  auto now = node_status(facts, _desired.assignments(), _sequence + 1, _clock.wall->unix_ms());
  if (_push) {
    // One answer may come late: the next is asked for after the interval and
    // may take its whole deadline.
    const auto valid_for = 2 * _options.interval + std::chrono::duration_cast<std::chrono::milliseconds>(_options.describe_deadline);
    for (const auto& check : health_checks(facts, now)) _push(check, valid_for);
  }
  // Unsettled: this node lost its disk, and a peer held an older report.
  if (_unwritten || !_store.versions(model::key(now)).empty() || !_last || !same_report(*_last, now)) {
    ++_sequence;
    _unwritten = false;
    for (const auto& condition : now.conditions) _logger.warn(condition);
    write(now);
    if (_publish) _publish(now);
    _last = std::move(now);
  }
  _clock.after(_options.interval, [self = shared_from_this()] { self->ask(); });
}

void StatusReporter::write(const model::NodeStatus& status) {
  const auto key = model::key(status);
  store::replace(_store, key, model::encode(status), _options.write_deadline, _executor,
                 [self = shared_from_this(), key](runtime::Result<runtime::Done> result) {
                   if (result.ok()) return;
                   dannan::contract::Lock lock(self->_mutex);
                   if (self->_stopped) return;
                   self->_unwritten = true;
                   self->_logger.warn("writing " + key + ": " + result.error().message);
                 });
}

}  // namespace louhi::node
