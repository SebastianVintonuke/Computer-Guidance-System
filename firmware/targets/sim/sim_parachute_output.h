#pragma once

#include "flight_model.h"
#include "parachute_output_port.h"

/// IParachuteOutput implementation that opens a parachute of the simulated rocket, so that the flight
/// depends on what the firmware orders. Without the order, the rocket comes down without that parachute.
class SimParachuteOutput : public IParachuteOutput {
	public:
		/// @param rocket The simulated rocket. Must outlive this object.
		/// @param deploy_parachute The method of the rocket that opens this parachute.
		SimParachuteOutput(FlightModel& rocket, void (FlightModel::*deploy_parachute)())
			: rocket_(rocket), deploy_parachute_(deploy_parachute) {}

		/// @return true, because there is nothing to prepare.
		bool begin() override { return true; }

		void prepare(uint32_t) override {}
		void deploy(uint32_t) override { (rocket_.*deploy_parachute_)(); }
		void finish(uint32_t) override {}
		void update(uint32_t) override {}

	private:
		FlightModel& rocket_;
		void (FlightModel::*deploy_parachute_)();
};
