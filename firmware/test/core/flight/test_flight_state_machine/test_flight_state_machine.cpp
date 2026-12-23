#include <math.h>
#include <unity.h>

#include <initializer_list>

#include "flight/flight_state_machine.h"

using flight::FlightStateMachine;
using flight::Output;
using flight::Reason;
using flight::State;

void setUp() {}
void tearDown() {}

static constexpr float kP0Pa = 101325.0f;
static constexpr float kGravity = 9.80665f;
// The default parameters, so that the tests follow when they are tuned.
static const flight::Config kDefaults;

/// Tests for flight_state_machine. Sequences from docs/state-machine.md, with its default parameters.
class TestFlightStateMachine {
	public:
		static void run() {
			RUN_TEST(firstUpdateReportsBoot);
			RUN_TEST(staysPoweredOnWithSwitchOpen);
			RUN_TEST(armsAfterDebounceAndCalibration);
			RUN_TEST(calibrationAveragesGyroAndPressure);
			RUN_TEST(movingRestartsCalibration);
			RUN_TEST(keepsRestartingWhileMoving);
			RUN_TEST(spreadAtTheLimitStillArms);
			RUN_TEST(bounceDoesNotStartCalibration);
			RUN_TEST(failedSelfTestBlocksArming);
			RUN_TEST(openingSwitchRestartsCalibration);
			RUN_TEST(missingSamplesBlockArming);
			RUN_TEST(openingSwitchDisarms);
			RUN_TEST(briefOpeningDoesNotDisarm);
			RUN_TEST(disarmingClearsAltitude);
			RUN_TEST(canRearmAndRecalibrates);
			RUN_TEST(sustainedAccelLaunches);
			RUN_TEST(accelSpikeDoesNotLaunch);
			RUN_TEST(altitudeLaunchesAsBackup);
			RUN_TEST(switchIsIgnoredInFlight);
			RUN_TEST(apogeeAfterConsecutiveDrops);
			RUN_TEST(noApogeeDuringLockout);
			RUN_TEST(transientDuringLockoutDoesNotCauseApogee);
			RUN_TEST(interruptedDropsDoNotCauseApogee);
			RUN_TEST(apogeeTimeout);
			RUN_TEST(apogeeMovesToStabilizationOnNextUpdate);
			RUN_TEST(drogueDeploysOnceAtApogee);
			RUN_TEST(drogueDeploysOnApogeeTimeoutToo);
			RUN_TEST(nothingDeploysBeforeApogee);
			RUN_TEST(mainDeploysBelowItsAltitude);
			RUN_TEST(noMainAboveItsAltitude);
			RUN_TEST(interruptedSamplesDoNotDeployMain);
			RUN_TEST(mainWaitsForItsDelayAfterLowApogee);
			RUN_TEST(mainDeploysOnTimeoutCountedFromApogee);
			RUN_TEST(noLandingBeforeMainDeploys);
			RUN_TEST(mainDeploysOnce);
			RUN_TEST(landedWhenStillAtOneG);
			RUN_TEST(noLandingWhileAltitudeChanges);
			RUN_TEST(noLandingAwayFromOneG);
			RUN_TEST(landedTimeoutCountsFromApogee);
			RUN_TEST(waitingIsFinal);
			RUN_TEST(worksAcrossClockWrap);
			RUN_TEST(reportsAltitudeInCentimeters);
			RUN_TEST(ratesDependOnState);
			RUN_TEST(namesMatchLogEnums);
			RUN_TEST(launchWithoutClimbGoesBackToArmed);
			RUN_TEST(launchNotConfirmedThenSwitchDisarms);
			RUN_TEST(inertialHeightAloneConfirms);
			RUN_TEST(outputsArePreparedOnceOnConfirmation);
			RUN_TEST(outputsWaitForPrepareAfterLaunch);
			RUN_TEST(notConfirmedNeverPrepares);
			RUN_TEST(benchRehearsalFiresByTime);
			RUN_TEST(imuOnlyHandMotionIsNotAFlight);
			RUN_TEST(imuOnlyArmsWithoutBarometer);
			RUN_TEST(imuOnlyIgnoresBarometer);
			RUN_TEST(imuOnlyApogeeWhenVelocityTurns);
			RUN_TEST(imuOnlyKnockOnPadDoesNotCount);
			RUN_TEST(imuOnlyShakyThrustKeepsIntegrating);
			RUN_TEST(imuOnlyMainAfterItsDelay);
			RUN_TEST(imuOnlyLandsWhenStill);
			RUN_TEST(imuOnlyNoLandingWhileTurning);
		}

	private:
		static uint32_t ms(uint32_t value) { return value * 1000; }

		static ImuSample accelG(float g, float gyro_rad_s = 0.0f) {
			return {0.0f, 0.0f, g * kGravity, gyro_rad_s, gyro_rad_s, gyro_rad_s};
		}

		static BaroSample atAltitude(float altitude_m) {
			return {kP0Pa * powf(1.0f - altitude_m / 44330.0f, 5.255f), 20.0f};
		}

		static void assertTransition(const Output& out, State from, State to, Reason reason) {
			TEST_ASSERT_TRUE(out.transition);
			TEST_ASSERT_EQUAL_UINT8(from, out.from);
			TEST_ASSERT_EQUAL_UINT8(to, out.to);
			TEST_ASSERT_EQUAL_UINT8(reason, out.reason);
			TEST_ASSERT_EQUAL_UINT8(to, out.state);
		}

		/// Runs from boot until the calibration has started and returns the current time.
		static uint32_t startCalibration(FlightStateMachine& fsm, uint32_t t) {
			fsm.update(t, false, true);
			fsm.update(t, true, true);
			t += ms(200);
			fsm.update(t, true, true);
			return t;
		}

		static uint32_t arm(FlightStateMachine& fsm, uint32_t t) {
			t = startCalibration(fsm, t);
			t += ms(1000);
			fsm.onImu(t, accelG(1.0f));
			fsm.onBaro(t, atAltitude(0.0f));
			fsm.update(t, true, true);
			t += ms(1000);
			fsm.onImu(t, accelG(1.0f));
			fsm.onBaro(t, atAltitude(0.0f));
			const Output out = fsm.update(t, true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Armed, out.state);
			return t;
		}

		/// Runs until a launch is detected, without the rocket climbing, and returns the current time.
		static uint32_t launchUnconfirmed(FlightStateMachine& fsm, uint32_t t) {
			t = arm(fsm, t);
			t += ms(10);
			fsm.onImu(t, accelG(5.0f));
			t += ms(100);
			fsm.onImu(t, accelG(5.0f));
			const Output out = fsm.update(t, true, true);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, out.state);
			return t;
		}

		/// Runs until a launch is detected and the barometer confirms the flight, and returns the current time.
		static uint32_t launch(FlightStateMachine& fsm, uint32_t t) {
			t = launchUnconfirmed(fsm, t);
			fsm.onBaro(t, atAltitude(20.0f));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t, true, true).state);
			return t;
		}

		/// With the IMU alone, runs a real climb: 1 s at 5 g measured, about 20 m. Returns the time of the launch.
		static uint32_t launchImuOnly(FlightStateMachine& fsm) {
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(10), accelG(1.0f));
			uint32_t launch_us = 0;
			for (int i = 0; i < 100; i++) {
				const Output out = imuStep(fsm, t += ms(10), accelG(5.0f));
				if (out.transition && out.to == State::InFlight) launch_us = t;
			}
			TEST_ASSERT_NOT_EQUAL_UINT32(0, launch_us);
			return launch_us;
		}

		static uint32_t reachStabilization(FlightStateMachine& fsm, uint32_t t) {
			t = launch(fsm, t);
			t += ms(kDefaults.apogee_timeout_ms);
			fsm.update(t, true, true);
			t += ms(10);
			const Output out = fsm.update(t, true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, out.state);
			return t;
		}

		static uint32_t reachDescent(FlightStateMachine& fsm, uint32_t t) {
			t = reachStabilization(fsm, t) + ms(kDefaults.main_timeout_ms);
			const Output out = fsm.update(t, true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Descent, out.state);
			return t;
		}

		static void firstUpdateReportsBoot() {
			FlightStateMachine fsm;
			assertTransition(fsm.update(0, false, true), State::PoweredOn, State::PoweredOn, Reason::Boot);
			TEST_ASSERT_FALSE(fsm.update(1, false, true).transition);
		}

		static void staysPoweredOnWithSwitchOpen() {
			FlightStateMachine fsm;
			fsm.update(0, false, true);
			fsm.onImu(ms(5000), accelG(1.0f));
			fsm.onBaro(ms(5000), atAltitude(0.0f));
			const Output out = fsm.update(ms(10000), false, true);
			TEST_ASSERT_EQUAL_UINT8(State::PoweredOn, out.state);
			TEST_ASSERT_FALSE(out.calibrated);
		}

		static void armsAfterDebounceAndCalibration() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			fsm.onImu(t + ms(1), accelG(1.0f));
			fsm.onBaro(t + ms(1), atAltitude(0.0f));
			TEST_ASSERT_EQUAL_UINT8(State::PoweredOn, fsm.update(t + ms(1999), true, true).state);

			const Output out = fsm.update(t + ms(2000), true, true);
			assertTransition(out, State::PoweredOn, State::Armed, Reason::ArmSwitchOn);
			TEST_ASSERT_TRUE(out.calibrated);
		}

		static void calibrationAveragesGyroAndPressure() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			// A large bias, about 17.5 °/s, with a small spread: the rocket is still.
			fsm.onImu(t + ms(1), accelG(1.0f, 0.300f));
			fsm.onImu(t + ms(2), accelG(1.0f, 0.310f));
			fsm.onBaro(t + ms(1), {100000.0f, 20.0f});
			fsm.onBaro(t + ms(2), {100010.0f, 20.0f});
			const Output out = fsm.update(t + ms(2000), true, true);
			TEST_ASSERT_TRUE(out.calibrated);
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.305f, out.calibration.gx_bias_rad_s);
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.305f, out.calibration.gy_bias_rad_s);
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.305f, out.calibration.gz_bias_rad_s);
			TEST_ASSERT_FLOAT_WITHIN(0.02f, 100005.0f, out.calibration.p0_pa);
		}

		static void movingRestartsCalibration() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			fsm.onImu(t + ms(1), accelG(1.0f, 0.02f));
			fsm.onBaro(t + ms(1), atAltitude(0.0f));
			// 0.035 rad/s more is about 2 °/s, above calib_gyro_spread_dps: it moved at 1000 ms.
			fsm.onImu(t + ms(1000), accelG(1.0f, 0.055f));
			fsm.onImu(t + ms(1100), accelG(1.0f, 0.02f));
			fsm.onBaro(t + ms(1100), atAltitude(0.0f));
			TEST_ASSERT_FALSE(fsm.update(t + ms(2000), true, true).calibrated);
			TEST_ASSERT_FALSE(fsm.update(t + ms(2999), true, true).calibrated);

			const Output out = fsm.update(t + ms(3000), true, true);
			assertTransition(out, State::PoweredOn, State::Armed, Reason::ArmSwitchOn);
			// The sample taken while moving is not in the mean.
			TEST_ASSERT_FLOAT_WITHIN(1e-5f, 0.02f, out.calibration.gx_bias_rad_s);
		}

		static void keepsRestartingWhileMoving() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			for (uint32_t i = 0; i < 50; i++) {
				const float gyro_rad_s = (i % 2 == 0) ? 0.0f : 0.1f;
				fsm.onImu(t + ms(100 * i), accelG(1.0f, gyro_rad_s));
				fsm.onBaro(t + ms(100 * i), atAltitude(0.0f));
				TEST_ASSERT_EQUAL_UINT8(State::PoweredOn, fsm.update(t + ms(100 * i), true, true).state);
			}
		}

		static void spreadAtTheLimitStillArms() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			// 0.025 rad/s is about 1.43 °/s, just below calib_gyro_spread_dps.
			fsm.onImu(t + ms(1), accelG(1.0f, 0.020f));
			fsm.onImu(t + ms(500), accelG(1.0f, 0.045f));
			fsm.onImu(t + ms(1000), accelG(1.0f, 0.025f));
			fsm.onBaro(t + ms(1), atAltitude(0.0f));
			TEST_ASSERT_TRUE(fsm.update(t + ms(2000), true, true).calibrated);
		}

		static void bounceDoesNotStartCalibration() {
			FlightStateMachine fsm;
			fsm.update(0, false, true);
			fsm.update(ms(1), true, true);
			fsm.update(ms(100), false, true);
			fsm.update(ms(150), true, true);
			fsm.onImu(ms(160), accelG(1.0f));
			fsm.onBaro(ms(160), atAltitude(0.0f));
			// Closed since 150 ms, so the debounce ends at 350 ms and the calibration at 2350 ms at the
			// earliest.
			TEST_ASSERT_EQUAL_UINT8(State::PoweredOn, fsm.update(ms(349), true, true).state);
			TEST_ASSERT_FALSE(fsm.update(ms(2300), true, true).calibrated);
		}

		static void failedSelfTestBlocksArming() {
			FlightStateMachine fsm;
			fsm.update(0, false, false);
			fsm.update(1, true, false);
			fsm.update(ms(200), true, false);
			fsm.update(ms(201), true, false);
			fsm.onImu(ms(300), accelG(1.0f));
			fsm.onBaro(ms(300), atAltitude(0.0f));
			TEST_ASSERT_EQUAL_UINT8(State::PoweredOn, fsm.update(ms(10000), true, false).state);
		}

		static void openingSwitchRestartsCalibration() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			fsm.onImu(t + ms(1), accelG(1.0f));
			fsm.onBaro(t + ms(1), atAltitude(0.0f));
			fsm.update(t + ms(1000), false, true);
			fsm.update(t + ms(1200), false, true);
			t += ms(1200);

			fsm.update(t, true, true);
			t += ms(200);
			fsm.update(t, true, true);
			fsm.onImu(t + ms(1), accelG(1.0f));
			fsm.onBaro(t + ms(1), atAltitude(0.0f));
			TEST_ASSERT_FALSE(fsm.update(t + ms(1999), true, true).calibrated);
			TEST_ASSERT_TRUE(fsm.update(t + ms(2000), true, true).calibrated);
		}

		static void missingSamplesBlockArming() {
			FlightStateMachine fsm;
			uint32_t t = startCalibration(fsm, 0);
			fsm.onImu(t + ms(1), accelG(1.0f));
			TEST_ASSERT_EQUAL_UINT8(State::PoweredOn, fsm.update(t + ms(5000), true, true).state);
			fsm.onBaro(t + ms(5001), atAltitude(0.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t + ms(5002), true, true).state);
		}

		static void openingSwitchDisarms() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.update(t, false, true);
			const Output out = fsm.update(t + ms(200), false, true);
			assertTransition(out, State::Armed, State::PoweredOn, Reason::ArmSwitchOff);
		}

		static void briefOpeningDoesNotDisarm() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.update(t, false, true);
			fsm.update(t + ms(199), true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t + ms(400), false, true).state);
		}

		static void disarmingClearsAltitude() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.onBaro(t, atAltitude(10.0f));
			fsm.update(t, false, true);
			t += ms(200);
			TEST_ASSERT_EQUAL_INT32(0, fsm.update(t, false, true).alt_cm);
			fsm.onBaro(t + ms(1), atAltitude(10.0f));
			TEST_ASSERT_EQUAL_INT32(0, fsm.update(t + ms(1), false, true).alt_cm);
		}

		static void canRearmAndRecalibrates() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.update(t, false, true);
			t += ms(200);
			fsm.update(t, false, true);

			fsm.update(t, true, true);
			t += ms(200);
			fsm.update(t, true, true);
			fsm.onImu(t + ms(1), accelG(1.0f));
			fsm.onBaro(t + ms(1), {100000.0f, 20.0f});
			const Output out = fsm.update(t + ms(2000), true, true);
			assertTransition(out, State::PoweredOn, State::Armed, Reason::ArmSwitchOn);
			TEST_ASSERT_FLOAT_WITHIN(0.02f, 100000.0f, out.calibration.p0_pa);
		}

		static void sustainedAccelLaunches() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.onImu(t, accelG(3.5f));
			fsm.onImu(t + ms(99), accelG(3.5f));
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t + ms(99), true, true).state);
			fsm.onImu(t + ms(100), accelG(3.5f));
			const Output out = fsm.update(t + ms(100), true, true);
			assertTransition(out, State::Armed, State::InFlight, Reason::LaunchAccel);
		}

		static void accelSpikeDoesNotLaunch() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.onImu(t, accelG(8.0f));
			fsm.onImu(t + ms(50), accelG(1.0f));
			fsm.onImu(t + ms(60), accelG(8.0f));
			fsm.onImu(t + ms(120), accelG(8.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t + ms(120), true, true).state);
		}

		static void altitudeLaunchesAsBackup() {
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			fsm.onBaro(t, atAltitude(19.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t, true, true).state);
			fsm.onBaro(t + ms(40), atAltitude(21.0f));
			const Output out = fsm.update(t + ms(40), true, true);
			assertTransition(out, State::Armed, State::InFlight, Reason::LaunchBaro);
		}

		static void switchIsIgnoredInFlight() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0);
			fsm.update(t, false, true);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(1000), false, true).state);
		}

		static void apogeeAfterConsecutiveDrops() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0) + ms(3000);
			fsm.onBaro(t, atAltitude(100.0f));
			for (int i = 1; i <= 4; i++) fsm.onBaro(t + ms(i * 40), atAltitude(97.0f));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(160), true, true).state);
			fsm.onBaro(t + ms(200), atAltitude(97.0f));
			const Output out = fsm.update(t + ms(200), true, true);
			assertTransition(out, State::InFlight, State::Apogee, Reason::ApogeeBaro);
		}

		static void noApogeeDuringLockout() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0);
			fsm.onBaro(t + ms(100), atAltitude(100.0f));
			for (int i = 1; i <= 10; i++) fsm.onBaro(t + ms(100 + i * 40), atAltitude(50.0f));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(2999), true, true).state);
		}

		static void transientDuringLockoutDoesNotCauseApogee() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0);
			fsm.onBaro(t + ms(100), atAltitude(500.0f));
			t += ms(3000);
			for (int i = 0; i < 10; i++) fsm.onBaro(t + ms(i * 40), atAltitude(100.0f + i));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(400), true, true).state);
		}

		static void interruptedDropsDoNotCauseApogee() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0) + ms(3000);
			fsm.onBaro(t, atAltitude(100.0f));
			for (int i = 1; i <= 4; i++) fsm.onBaro(t + ms(i * 40), atAltitude(97.0f));
			fsm.onBaro(t + ms(200), atAltitude(99.5f));
			for (int i = 6; i <= 9; i++) fsm.onBaro(t + ms(i * 40), atAltitude(97.0f));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(360), true, true).state);
		}

		static void apogeeTimeout() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(kDefaults.apogee_timeout_ms - 1), true, true).state);
			const Output out = fsm.update(t + ms(kDefaults.apogee_timeout_ms), true, true);
			assertTransition(out, State::InFlight, State::Apogee, Reason::ApogeeTimeout);
		}

		static void apogeeMovesToStabilizationOnNextUpdate() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0) + ms(kDefaults.apogee_timeout_ms);
			TEST_ASSERT_EQUAL_UINT8(State::Apogee, fsm.update(t, true, true).state);
			const Output out = fsm.update(t + 1, true, true);
			assertTransition(out, State::Apogee, State::Stabilization, Reason::ApogeeActionDone);
		}

		static void drogueDeploysOnceAtApogee() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0) + ms(3000);
			fsm.onBaro(t, atAltitude(100.0f));
			for (int i = 1; i <= 5; i++) fsm.onBaro(t + ms(i * 40), atAltitude(97.0f));
			const Output at_apogee = fsm.update(t + ms(200), true, true);
			assertTransition(at_apogee, State::InFlight, State::Apogee, Reason::ApogeeBaro);
			TEST_ASSERT_TRUE(at_apogee.deploy_drogue);
			TEST_ASSERT_FALSE(at_apogee.deploy_main);

			const Output next = fsm.update(t + ms(201), true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, next.state);
			TEST_ASSERT_FALSE(next.deploy_drogue);
			TEST_ASSERT_FALSE(fsm.update(t + ms(202), true, true).deploy_drogue);
		}

		static void drogueDeploysOnApogeeTimeoutToo() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0);
			TEST_ASSERT_TRUE(fsm.update(t + ms(kDefaults.apogee_timeout_ms), true, true).deploy_drogue);
		}

		static void nothingDeploysBeforeApogee() {
			FlightStateMachine fsm;
			fsm.update(0, false, true);
			uint32_t t = arm(fsm, 1);
			fsm.onImu(t + ms(1), accelG(5.0f));
			fsm.onImu(t + ms(102), accelG(5.0f));
			const Output launched = fsm.update(t + ms(102), true, true);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, launched.state);
			TEST_ASSERT_FALSE(launched.deploy_drogue);
			TEST_ASSERT_FALSE(launched.deploy_main);
			const Output flying = fsm.update(t + ms(1000), true, true);
			TEST_ASSERT_FALSE(flying.deploy_drogue);
			TEST_ASSERT_FALSE(flying.deploy_main);
		}

		static void mainDeploysBelowItsAltitude() {
			FlightStateMachine fsm;
			uint32_t t = reachStabilization(fsm, 0) + ms(2000);
			fsm.onBaro(t, atAltitude(151.0f));
			for (int i = 1; i <= 4; i++) fsm.onBaro(t + ms(i * 40), atAltitude(149.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(t + ms(160), true, true).state);
			fsm.onBaro(t + ms(200), atAltitude(149.0f));
			const Output out = fsm.update(t + ms(200), true, true);
			assertTransition(out, State::Stabilization, State::Descent, Reason::MainAltitude);
			TEST_ASSERT_TRUE(out.deploy_main);
			TEST_ASSERT_FALSE(out.deploy_drogue);
		}

		static void noMainAboveItsAltitude() {
			FlightStateMachine fsm;
			uint32_t t = reachStabilization(fsm, 0) + ms(2000);
			for (int i = 0; i < 20; i++) fsm.onBaro(t + ms(i * 40), atAltitude(151.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(t + ms(800), true, true).state);
		}

		static void interruptedSamplesDoNotDeployMain() {
			FlightStateMachine fsm;
			uint32_t t = reachStabilization(fsm, 0) + ms(2000);
			for (int i = 0; i < 4; i++) fsm.onBaro(t + ms(i * 40), atAltitude(149.0f));
			fsm.onBaro(t + ms(160), atAltitude(151.0f));
			for (int i = 5; i < 9; i++) fsm.onBaro(t + ms(i * 40), atAltitude(149.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(t + ms(360), true, true).state);
		}

		static void mainWaitsForItsDelayAfterLowApogee() {
			FlightStateMachine fsm;
			// The state machine reached the apogee 10 ms before this time.
			uint32_t t = reachStabilization(fsm, 0);
			const uint32_t delay_ms = kDefaults.main_delay_ms;
			for (uint32_t at = 0; at < delay_ms - 200; at += 40) fsm.onBaro(t + ms(at), atAltitude(50.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(t + ms(delay_ms - 240), true, true).state);
			for (uint32_t at = delay_ms; at < delay_ms + 200; at += 40) fsm.onBaro(t + ms(at), atAltitude(50.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t + ms(delay_ms + 160), true, true).state);
		}

		static void mainDeploysOnTimeoutCountedFromApogee() {
			FlightStateMachine fsm;
			uint32_t apogee = launch(fsm, 0) + ms(kDefaults.apogee_timeout_ms);
			fsm.update(apogee, true, true);
			fsm.update(apogee + ms(10), true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(apogee + ms(kDefaults.main_timeout_ms - 1), true, true).state);
			const Output out = fsm.update(apogee + ms(kDefaults.main_timeout_ms), true, true);
			assertTransition(out, State::Stabilization, State::Descent, Reason::MainTimeout);
			TEST_ASSERT_TRUE(out.deploy_main);
		}

		static void noLandingBeforeMainDeploys() {
			FlightStateMachine fsm;
			uint32_t t = reachStabilization(fsm, 0);
			fsm.onImu(t, accelG(1.0f));
			for (int i = 0; i <= 20; i++) fsm.onBaro(t + ms(i * 1000), atAltitude(200.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(t + ms(20000), true, true).state);
		}

		static void mainDeploysOnce() {
			FlightStateMachine fsm;
			uint32_t t = reachDescent(fsm, 0);
			TEST_ASSERT_FALSE(fsm.update(t + 1, true, true).deploy_main);
			fsm.onBaro(t + 2, atAltitude(50.0f));
			TEST_ASSERT_FALSE(fsm.update(t + 3, true, true).deploy_main);
		}

		static void landedWhenStillAtOneG() {
			FlightStateMachine fsm;
			uint32_t t = reachDescent(fsm, 0);
			fsm.onImu(t, accelG(1.0f));
			fsm.onBaro(t, atAltitude(10.0f));
			fsm.onBaro(t + ms(2500), atAltitude(11.0f));
			fsm.onBaro(t + ms(4999), atAltitude(10.5f));
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t + ms(4999), true, true).state);
			fsm.onBaro(t + ms(5000), atAltitude(10.5f));
			const Output out = fsm.update(t + ms(5000), true, true);
			assertTransition(out, State::Descent, State::Waiting, Reason::Landed);
			TEST_ASSERT_FALSE(out.deploy_drogue);
			TEST_ASSERT_FALSE(out.deploy_main);
		}

		static void noLandingWhileAltitudeChanges() {
			FlightStateMachine fsm;
			uint32_t t = reachDescent(fsm, 0);
			fsm.onImu(t, accelG(1.0f));
			for (int i = 0; i <= 10; i++) fsm.onBaro(t + ms(i * 1000), atAltitude(200.0f - i * 5.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t + ms(10000), true, true).state);
		}

		static void noLandingAwayFromOneG() {
			FlightStateMachine fsm;
			uint32_t t = reachDescent(fsm, 0);
			fsm.onImu(t, accelG(1.5f));
			fsm.onBaro(t, atAltitude(10.0f));
			fsm.onBaro(t + ms(6000), atAltitude(10.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t + ms(6000), true, true).state);
			fsm.onImu(t + ms(6001), accelG(1.1f));
			fsm.onBaro(t + ms(6040), atAltitude(10.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Waiting, fsm.update(t + ms(6040), true, true).state);
		}

		static void landedTimeoutCountsFromApogee() {
			FlightStateMachine fsm;
			uint32_t t = launch(fsm, 0) + ms(kDefaults.apogee_timeout_ms);
			fsm.update(t, true, true);
			fsm.update(t + ms(10), true, true);
			fsm.update(t + ms(kDefaults.main_timeout_ms), true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t + ms(kDefaults.landed_timeout_ms - 1), true, true).state);
			const Output out = fsm.update(t + ms(kDefaults.landed_timeout_ms), true, true);
			assertTransition(out, State::Descent, State::Waiting, Reason::LandedTimeout);
		}

		static void waitingIsFinal() {
			FlightStateMachine fsm;
			uint32_t t = reachDescent(fsm, 0) + ms(kDefaults.landed_timeout_ms);
			TEST_ASSERT_EQUAL_UINT8(State::Waiting, fsm.update(t, true, true).state);
			fsm.onImu(t + 1, accelG(5.0f));
			fsm.onBaro(t + 1, atAltitude(100.0f));
			const Output out = fsm.update(t + ms(100000), false, true);
			TEST_ASSERT_EQUAL_UINT8(State::Waiting, out.state);
			TEST_ASSERT_FALSE(out.transition);
		}

		static void worksAcrossClockWrap() {
			FlightStateMachine fsm;
			// The launch happens about 2.7 s before the wrap, and the apogee timeout ends after it.
			uint32_t t = launch(fsm, UINT32_MAX - ms(5000));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(1000), true, true).state);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(kDefaults.apogee_timeout_ms - 1), true, true).state);
			TEST_ASSERT_EQUAL_UINT8(State::Apogee, fsm.update(t + ms(kDefaults.apogee_timeout_ms), true, true).state);
		}

		static void reportsAltitudeInCentimeters() {
			FlightStateMachine fsm;
			TEST_ASSERT_EQUAL_INT32(0, fsm.update(0, false, true).alt_cm);
			uint32_t t = arm(fsm, 1);
			fsm.onBaro(t, atAltitude(10.0f));
			TEST_ASSERT_INT32_WITHIN(5, 1000, fsm.update(t, true, true).alt_cm);
		}

		static void ratesDependOnState() {
			const flight::Rates powered_on = flight::ratesFor(State::PoweredOn);
			TEST_ASSERT_EQUAL_UINT32(100000, powered_on.imu_period_us);
			TEST_ASSERT_EQUAL_UINT32(200000, powered_on.baro_period_us);
			TEST_ASSERT_EQUAL_UINT32(1000000, powered_on.status_period_us);

			for (State state :
			     {State::Armed, State::InFlight, State::Apogee, State::Stabilization, State::Descent}) {
				const flight::Rates full = flight::ratesFor(state);
				TEST_ASSERT_EQUAL_UINT32(10000, full.imu_period_us);
				TEST_ASSERT_EQUAL_UINT32(40000, full.baro_period_us);
				TEST_ASSERT_EQUAL_UINT32(100000, full.status_period_us);
			}

			const flight::Rates waiting = flight::ratesFor(State::Waiting);
			TEST_ASSERT_EQUAL_UINT32(0, waiting.imu_period_us);
			TEST_ASSERT_EQUAL_UINT32(1000000, waiting.baro_period_us);
			TEST_ASSERT_EQUAL_UINT32(1000000, waiting.status_period_us);
		}

		static void namesMatchLogEnums() {
			TEST_ASSERT_EQUAL_STRING("POWERED_ON", flight::stateName(State::PoweredOn));
			TEST_ASSERT_EQUAL_STRING("DESCENT", flight::stateName(State::Descent));
			TEST_ASSERT_EQUAL_STRING("WAITING", flight::stateName(State::Waiting));
			TEST_ASSERT_EQUAL_STRING("BOOT", flight::reasonName(Reason::Boot));
			TEST_ASSERT_EQUAL_STRING("LANDED_TIMEOUT", flight::reasonName(Reason::LandedTimeout));
			TEST_ASSERT_EQUAL_STRING("APOGEE_IMU", flight::reasonName(Reason::ApogeeImu));
			TEST_ASSERT_EQUAL_STRING("MAIN_DELAY", flight::reasonName(Reason::MainDelay));
			TEST_ASSERT_EQUAL_STRING("LAUNCH_NOT_CONFIRMED", flight::reasonName(Reason::LaunchNotConfirmed));
			TEST_ASSERT_EQUAL_STRING("MAIN_ALTITUDE", flight::reasonName(Reason::MainAltitude));
			TEST_ASSERT_EQUAL_STRING("MAIN_TIMEOUT", flight::reasonName(Reason::MainTimeout));
			TEST_ASSERT_EQUAL_UINT8(5, State::Descent);
			TEST_ASSERT_EQUAL_UINT8(6, State::Waiting);
			TEST_ASSERT_EQUAL_UINT8(9, Reason::LandedTimeout);
			TEST_ASSERT_EQUAL_UINT8(11, Reason::MainTimeout);

			// A value after the last one would be missing from the log's enums.
			TEST_ASSERT_EQUAL_STRING("", flight::stateName(static_cast<State>(flight::kStateCount)));
			TEST_ASSERT_EQUAL_STRING("", flight::reasonName(static_cast<Reason>(flight::kReasonCount)));
		}

		static flight::Config imuOnly() {
			flight::Config config;
			config.use_baro = false;
			return config;
		}

		/// Feeds an IMU sample and runs the state machine.
		static Output imuStep(FlightStateMachine& fsm, uint32_t t, const ImuSample& sample) {
			fsm.onImu(t, sample);
			return fsm.update(t, true, true);
		}

		/// With the IMU alone, runs from launch to the moment the main opens and returns the current time.
		static uint32_t reachDescentImuOnly(FlightStateMachine& fsm) {
			uint32_t t = launchImuOnly(fsm) + ms(kDefaults.apogee_timeout_ms);
			fsm.update(t, true, true);
			t += ms(kDefaults.main_delay_ms);
			fsm.update(t, true, true);
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t, true, true).state);
			return t;
		}

		static void imuOnlyArmsWithoutBarometer() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = startCalibration(fsm, 0);
			fsm.onImu(t + ms(1), accelG(1.0f));
			const Output out = fsm.update(t + ms(2000), true, true);
			assertTransition(out, State::PoweredOn, State::Armed, Reason::ArmSwitchOn);
		}

		static void imuOnlyIgnoresBarometer() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = arm(fsm, 0) + ms(100);
			fsm.onBaro(t, atAltitude(100.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t, true, true).state);
		}

		static void imuOnlyApogeeWhenVelocityTurns() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(10), accelG(1.0f));

			// 1 s at 5 g measured is 4 g upwards, 39.2 m/s at burnout. In free fall after that, the top comes 4 s
			// later, 5 s after the start.
			const uint32_t start = t;
			uint32_t apogee_us = 0;
			for (int i = 1; i <= 800 && apogee_us == 0; i++) {
				t = start + ms(10 * i);
				const Output out = imuStep(fsm, t, accelG(i <= 100 ? 5.0f : 0.0f));
				if (out.transition && out.to == State::Apogee) {
					assertTransition(out, State::InFlight, State::Apogee, Reason::ApogeeImu);
					TEST_ASSERT_TRUE(out.deploy_drogue);
					apogee_us = t;
				}
			}
			TEST_ASSERT_UINT32_WITHIN(ms(100), start + ms(5050), apogee_us);
		}

		static void imuOnlyKnockOnPadDoesNotCount() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(10), accelG(1.0f));
			// 50 ms at 6 g: too short for a launch. Without starting over, it would leave about 2.5 m/s upwards.
			for (int i = 0; i < 5; i++) imuStep(fsm, t += ms(10), accelG(6.0f));
			for (int i = 0; i < 50; i++) TEST_ASSERT_EQUAL_UINT8(State::Armed, imuStep(fsm, t += ms(10), accelG(1.0f)).state);

			const uint32_t start = t;
			uint32_t apogee_us = 0;
			for (int i = 1; i <= 800 && apogee_us == 0; i++) {
				t = start + ms(10 * i);
				const Output out = imuStep(fsm, t, accelG(i <= 100 ? 5.0f : 0.0f));
				if (out.transition && out.to == State::Apogee) apogee_us = t;
			}
			TEST_ASSERT_UINT32_WITHIN(ms(100), start + ms(5050), apogee_us);
		}

		static void imuOnlyMainAfterItsDelay() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = launchImuOnly(fsm) + ms(kDefaults.apogee_timeout_ms);
			assertTransition(fsm.update(t, true, true), State::InFlight, State::Apogee, Reason::ApogeeTimeout);
			const uint32_t apogee_us = t;
			TEST_ASSERT_EQUAL_UINT8(State::Stabilization, fsm.update(apogee_us + ms(kDefaults.main_delay_ms - 1), true, true).state);
			const Output out = fsm.update(apogee_us + ms(kDefaults.main_delay_ms), true, true);
			assertTransition(out, State::Stabilization, State::Descent, Reason::MainDelay);
			TEST_ASSERT_TRUE(out.deploy_main);
		}

		static void imuOnlyLandsWhenStill() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = reachDescentImuOnly(fsm);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(100), accelG(1.0f));
			TEST_ASSERT_EQUAL_UINT8(State::Descent, fsm.update(t, true, true).state);
			const Output out = imuStep(fsm, t += ms(100), accelG(1.0f));
			assertTransition(out, State::Descent, State::Waiting, Reason::Landed);
		}

		static void imuOnlyNoLandingWhileTurning() {
			FlightStateMachine fsm(imuOnly());
			uint32_t t = reachDescentImuOnly(fsm);
			// About 6 °/s on each axis, swinging under the parachute.
			for (int i = 0; i < 100; i++)
				TEST_ASSERT_EQUAL_UINT8(State::Descent, imuStep(fsm, t += ms(100), accelG(1.0f, 0.1f)).state);
		}

		static void launchWithoutClimbGoesBackToArmed() {
			FlightStateMachine fsm;
			// A knock on the pad: launch_g for launch_ms, but the rocket stays on the ground.
			uint32_t t = launchUnconfirmed(fsm, 0);
			fsm.onBaro(t + ms(1000), atAltitude(1.0f));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(2999), true, true).state);
			const Output out = fsm.update(t + ms(3000), true, true);
			assertTransition(out, State::InFlight, State::Armed, Reason::LaunchNotConfirmed);
			TEST_ASSERT_FALSE(out.deploy_drogue);
			TEST_ASSERT_FALSE(out.deploy_main);
			// Nothing deploys later either, not even at the apogee timeout.
			for (uint32_t s = 4; s <= 60; s++) {
				const Output later = fsm.update(t + ms(1000 * s), true, true);
				TEST_ASSERT_FALSE(later.deploy_drogue);
				TEST_ASSERT_EQUAL_UINT8(State::Armed, later.state);
			}
		}

		static void launchNotConfirmedThenSwitchDisarms() {
			FlightStateMachine fsm;
			uint32_t t = launchUnconfirmed(fsm, 0);
			fsm.update(t + ms(3000), true, true);
			fsm.update(t + ms(3100), false, true);
			assertTransition(fsm.update(t + ms(3300), false, true), State::Armed, State::PoweredOn, Reason::ArmSwitchOff);
		}

		static void inertialHeightAloneConfirms() {
			// With a barometer that stopped answering, the IMU's height is enough.
			FlightStateMachine fsm;
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 100; i++) fsm.onImu(t += ms(10), accelG(5.0f)), fsm.update(t, true, true);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t, true, true).state);
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t + ms(5000), true, true).state);
		}

		static void imuOnlyHandMotionIsNotAFlight() {
			// Like the hand test on the board: a pull of 6 g for 0.15 s, 7.4 m/s upwards, and then the hand brakes it to a
			// stop in 0.75 s. It climbs about 3.3 m.
			FlightStateMachine fsm(imuOnly());
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(10), accelG(1.0f));
			for (int i = 0; i < 15; i++) imuStep(fsm, t += ms(10), accelG(6.0f));
			for (int i = 0; i < 75; i++) imuStep(fsm, t += ms(10), accelG(0.0f));
			TEST_ASSERT_EQUAL_UINT8(State::InFlight, fsm.update(t, true, true).state);
			bool went_back = false;
			for (int i = 0; i < 500; i++) {
				const Output out = imuStep(fsm, t += ms(10), accelG(1.0f));
				TEST_ASSERT_FALSE(out.deploy_drogue);
				if (out.transition && out.reason == Reason::LaunchNotConfirmed) went_back = true;
			}
			TEST_ASSERT_TRUE(went_back);
			TEST_ASSERT_EQUAL_UINT8(State::Armed, fsm.update(t, true, true).state);
		}

		static void outputsArePreparedOnceOnConfirmation() {
			FlightStateMachine fsm;
			uint32_t t = launchUnconfirmed(fsm, 0);
			TEST_ASSERT_FALSE(fsm.update(t, true, true).prepare_outputs);
			fsm.onBaro(t + ms(500), atAltitude(20.0f));
			const Output confirmed = fsm.update(t + ms(500), true, true);
			TEST_ASSERT_TRUE(confirmed.prepare_outputs);
			TEST_ASSERT_FALSE(confirmed.transition);
			for (uint32_t s = 1; s < 30; s++) TEST_ASSERT_FALSE(fsm.update(t + ms(500 + 1000 * s), true, true).prepare_outputs);
		}

		static void outputsWaitForPrepareAfterLaunch() {
			flight::Config config;
			config.prepare_after_launch_ms = 5000;
			FlightStateMachine fsm(config);
			uint32_t t = launch(fsm, 0);
			for (uint32_t step = 1; step < 50; step++) TEST_ASSERT_FALSE(fsm.update(t + ms(100 * step), true, true).prepare_outputs);
			TEST_ASSERT_TRUE(fsm.update(t + ms(5000), true, true).prepare_outputs);
		}

		static void notConfirmedNeverPrepares() {
			FlightStateMachine fsm;
			uint32_t t = launchUnconfirmed(fsm, 0);
			for (uint32_t step = 1; step < 600; step++) TEST_ASSERT_FALSE(fsm.update(t + ms(100 * step), true, true).prepare_outputs);
		}

		static void benchRehearsalFiresByTime() {
			// The settings of the pico2-sd-rehearsal env, in targets/pico2/main.cpp.
			flight::Config config = imuOnly();
			config.confirm_alt_m = -1000.0f;
			config.prepare_after_launch_ms = 18000;
			config.apogee_lockout_ms = 20000;
			config.apogee_timeout_ms = 20000;
			config.main_delay_ms = 2000;
			FlightStateMachine fsm(config);
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(10), accelG(1.0f));

			// A pull by hand, as in the test on the board, and then the board lies still.
			uint32_t launch_us = 0, prepare_us = 0, drogue_us = 0, main_us = 0;
			for (int i = 1; i <= 3000; i++) {
				const float g = i <= 15 ? 6.0f : (i <= 90 ? 0.0f : 1.0f);
				const Output out = imuStep(fsm, t += ms(10), accelG(g));
				if (out.transition && out.to == State::InFlight) launch_us = t;
				if (out.prepare_outputs) prepare_us = t;
				if (out.deploy_drogue) {
					TEST_ASSERT_EQUAL_UINT8(Reason::ApogeeTimeout, out.reason);
					drogue_us = t;
				}
				if (out.deploy_main) main_us = t;
			}
			TEST_ASSERT_NOT_EQUAL_UINT32(0, launch_us);
			// The bank starts charging 2 s before the first igniter.
			TEST_ASSERT_UINT32_WITHIN(ms(10), launch_us + ms(18000), prepare_us);
			TEST_ASSERT_UINT32_WITHIN(ms(10), launch_us + ms(20000), drogue_us);
			TEST_ASSERT_UINT32_WITHIN(ms(10), drogue_us + ms(2000), main_us);
		}

		static void imuOnlyShakyThrustKeepsIntegrating() {
			// Like the H68 lighting up with the motor's vibration: 0.3 s swinging between 1.6 and 2.8 g, so half the samples
			// fall below launch_g, and then 2 s at 2.8 g. That is 3.5 m/s and then 38.8 m/s upwards, and the top comes
			// 3.96 s after burnout: 6.26 s after the start. Starting over on every dip would lose the first 3.5 m/s.
			FlightStateMachine fsm(imuOnly());
			uint32_t t = arm(fsm, 0);
			for (int i = 0; i < 50; i++) imuStep(fsm, t += ms(10), accelG(1.0f));
			const uint32_t start = t;
			uint32_t apogee_us = 0;
			for (int i = 1; i <= 1000 && apogee_us == 0; i++) {
				t = start + ms(10 * i);
				const float g = i <= 30 ? (i % 2 == 0 ? 2.8f : 1.6f) : (i <= 230 ? 2.8f : 0.0f);
				const Output out = imuStep(fsm, t, accelG(g));
				if (out.transition && out.to == State::Apogee) apogee_us = t;
			}
			TEST_ASSERT_UINT32_WITHIN(ms(100), start + ms(6310), apogee_us);
		}
};

int main() {
	UNITY_BEGIN();
	TestFlightStateMachine::run();
	return UNITY_END();
}
