#pragma once

#include <stdint.h>

#include "flight/flight_state_machine.h"

namespace flight {

/// Decides if the indicator is on at a time, so that each situation has its own rhythm.
///
/// Spec: docs/state-machine.md
///
/// @param state Current state.
/// @param self_test_ok true if the self-test passed.
/// @param t_us Current time.
/// @return true if the indicator must be on, false otherwise.
bool indicatorOn(State state, bool self_test_ok, uint32_t t_us);

}  // namespace flight
