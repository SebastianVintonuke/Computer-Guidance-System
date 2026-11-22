#include "firing/bank_sequencer.h"

#include "units.h"

namespace firing {
namespace {

bool hasElapsed(uint32_t now_us, uint32_t start_us, uint32_t duration_ms) {
	return now_us - start_us >= duration_ms * units::kUsPerMs;
}

bool validChannel(int channel) { return channel >= 0 && channel < kChannelCount; }

}  // namespace

void BankSequencer::prepare() {
	if (!finished_) keep_charged_ = true;
}

void BankSequencer::request(int channel) {
	if (!finished_ && validChannel(channel)) requested_[channel] = true;
}

void BankSequencer::finish() {
	finished_ = true;
	keep_charged_ = false;
	for (int channel = 0; channel < kChannelCount; channel++) {
		if (channel != channel_ || step_ != Step::Pulsing) requested_[channel] = fired_[channel];
	}
	if (step_ == Step::Charging || step_ == Step::Settling) {
		step_ = Step::Idle;
		channel_ = -1;
	}
}

Command BankSequencer::update(uint32_t now_us, float bank_v) {
	if (step_ == Step::Idle) {
		const int next = nextChannel();
		if (next >= 0) {
			channel_ = next;
			enter(Step::Charging, now_us);
		}
	}
	if (step_ == Step::Charging &&
	    (bank_v >= config_.min_fire_v || hasElapsed(now_us, step_start_us_, config_.max_charge_wait_ms))) {
		enter(Step::Settling, now_us);
	}
	if (step_ == Step::Settling && hasElapsed(now_us, step_start_us_, config_.charge_off_settle_ms))
		enter(Step::Pulsing, now_us);
	if (step_ == Step::Pulsing && hasElapsed(now_us, step_start_us_, config_.pulse_ms)) {
		fired_[channel_] = true;
		channel_ = -1;
		step_ = Step::Idle;
		// Nothing is left to fire, so nobody has to handle a charged bank afterwards.
		if (allFired()) keep_charged_ = false;
	}

	Command command;
	command.charge = step_ == Step::Charging || (step_ == Step::Idle && keep_charged_);
	if (step_ == Step::Pulsing) command.gate[channel_] = true;
	return command;
}

bool BankSequencer::fired(int channel) const { return validChannel(channel) && fired_[channel]; }

void BankSequencer::enter(Step step, uint32_t now_us) {
	step_ = step;
	step_start_us_ = now_us;
}

bool BankSequencer::allFired() const {
	for (bool fired : fired_) {
		if (!fired) return false;
	}
	return true;
}

int BankSequencer::nextChannel() const {
	for (int channel = 0; channel < kChannelCount; channel++) {
		if (requested_[channel] && !fired_[channel]) return channel;
	}
	return -1;
}

}  // namespace firing
