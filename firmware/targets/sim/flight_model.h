#pragma once

/// What an IMU attached to the rocket would feel, without errors, in the body frame of the log: z points to
/// the nose.
struct BodyMotion {
		double ax = 0.0, ay = 0.0, az = 0.0;  // Specific force in m/s^2: 1 g upwards at rest.
		double gx = 0.0, gy = 0.0, gz = 0.0;  // rad/s
		double vibration_ms2 = 0.0;           // Standard deviation of the vibration of the structure.
};

/// A vertical flight of an invented rocket, from the launch rail to the ground: the motor burns, the
/// rocket coasts up, it comes down with the parachutes it was ordered to open, and it lands and falls on
/// its side.
///
/// It is enough to exercise the firmware, and it is not meant to predict a real flight.
class FlightModel {
	public:
		/// Moves the flight forward.
		///
		/// @param t_s Time to reach. An earlier time does nothing.
		void advanceTo(double t_s);

		/// Starts opening the parachute that stabilizes the rocket. Only the first call has an effect.
		void deployDrogue();

		/// Starts opening the parachute for the descent. Only the first call has an effect.
		void deployMain();

		/// @return The altitude over the launch rail in m.
		double altitudeM() const { return altitude_m_; }

		/// @return What an IMU attached to the rocket feels now.
		BodyMotion motion() const;

		/// @return The time of the motor's ignition in s.
		double liftoffS() const;

		/// @return The time of the highest point in s, or a negative value if not reached yet.
		double apogeeS() const { return apogee_s_; }

		/// @return The highest altitude reached in m.
		double apogeeM() const { return apogee_m_; }

		/// @return The time of the landing in s, or a negative value if it has not landed.
		double landingS() const { return landing_s_; }

		/// @return The speed when it landed in m/s.
		double landingSpeedMs() const { return landing_speed_ms_; }

		/// @return When the drogue was ordered to open in s, or a negative value if it was not.
		double drogueS() const { return drogue_s_; }

		/// @return When the main parachute was ordered to open in s, or a negative value if it was not.
		double mainS() const { return main_s_; }

		/// @return The altitude when the main parachute was ordered to open in m.
		double mainAltitudeM() const { return main_altitude_m_; }

	private:
		enum class Phase { OnRail, Flying, Landed };

		/// Advances the flight by one integration step.
		void step();

		/// @return The acceleration on the vertical axis in m/s^2 during the flight.
		double flyingAccelMs2() const;

		Phase phase_ = Phase::OnRail;
		double t_s_ = 0.0;
		double altitude_m_ = 0.0;
		double velocity_ms_ = 0.0;
		double accel_ms2_ = 0.0;
		double apogee_s_ = -1.0;
		double apogee_m_ = 0.0;
		double landing_s_ = -1.0;
		double landing_speed_ms_ = 0.0;
		double impact_ms2_ = 0.0;
		double drogue_s_ = -1.0;
		double main_s_ = -1.0;
		double main_altitude_m_ = 0.0;
};
