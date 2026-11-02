import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, test } from 'node:test';

import {
	type Flight,
	reconstructFlight,
	type SensorTrack
} from '../src/lib/utils/flight/flightReconstruction.ts';
import {
	viewActiveParachute,
	viewAxesToggle,
	viewClock,
	viewFlightOrigin,
	viewLogDamage,
	viewLogVersion,
	viewPlaybackToggle,
	viewSensorCards,
	viewStageSteps,
	viewTimeline
} from '../src/pages/flight-page/flight-page.render.ts';

const FIXTURES = join(import.meta.dirname, '../../log-format/fixtures');

function fixtureFlight(name: string): Flight {
	return reconstructFlight(readFileSync(join(FIXTURES, `${name}.BIN`)));
}

/** A flight with only what the view of its sensors reads */
function flightWithSensor(track: SensorTrack): Flight {
	return { sensors: [track] } as unknown as Flight;
}

describe('viewStageSteps', () => {
	test('marks the stages before, at and after the current moment', () => {
		const flight = fixtureFlight('minimal');
		const statuses = viewStageSteps(flight, 1_020_000).map((step) => step.status);

		assert.deepEqual(statuses.slice(0, 3), ['done', 'current', 'pending']);
	});

	test('names each stage and says how it was entered', () => {
		const steps = viewStageSteps(fixtureFlight('minimal'), 1_020_000);

		assert.equal(steps[1]?.title, 'Armada');
		assert.equal(steps[1]?.detail, '1,02 s · ARM_SWITCH_ON');
		assert.equal(steps[1]?.disabled, false);
	});

	test('a stage the log never reached cannot be selected', () => {
		const steps = viewStageSteps(fixtureFlight('minimal'), 1_020_000);

		assert.equal(steps[2]?.detail, 'No se alcanzó en este log');
		assert.equal(steps[2]?.disabled, true);
	});
});

describe('viewActiveParachute', () => {
	const STATES = [
		'POWERED_ON',
		'ARMED',
		'IN_FLIGHT',
		'APOGEE',
		'STABILIZATION',
		'DESCENT',
		'WAITING'
	];

	/** A flight with only what the view of its parachutes reads, entering a state per second */
	function flightUpTo(lastStateIndex: number): Flight {
		return {
			stages: STATES.map((label) => ({ label })),
			transitions: STATES.slice(0, lastStateIndex + 1).map((label, stateIndex) => ({
				timeUs: stateIndex * 1_000_000,
				stateIndex,
				label
			})),
			initialStateIndex: 0
		} as unknown as Flight;
	}

	const parachuteLabelAt = (flight: Flight, timeUs: number) =>
		viewActiveParachute(flight, timeUs)?.label;

	test('no parachute is active before the apogee', () => {
		const flight = flightUpTo(6);

		for (const timeUs of [0, 1_000_000, 2_000_000, 2_999_999]) {
			assert.equal(parachuteLabelAt(flight, timeUs), undefined);
		}
	});

	test('the stabilization parachute is active from the apogee until the descent', () => {
		const flight = flightUpTo(6);

		for (const timeUs of [3_000_000, 4_000_000, 4_999_999]) {
			assert.equal(parachuteLabelAt(flight, timeUs), '1');
		}
	});

	test('the descent parachute replaces it until the landing', () => {
		const flight = flightUpTo(6);

		assert.equal(parachuteLabelAt(flight, 5_000_000), '2');
		assert.equal(parachuteLabelAt(flight, 5_999_999), '2');
		assert.equal(parachuteLabelAt(flight, 6_000_000), undefined);
	});

	test('a log cut during the descent keeps its parachute until the end', () => {
		assert.equal(parachuteLabelAt(flightUpTo(5), 60_000_000), '2');
	});
});

describe('viewAxesToggle', () => {
	test('says what pressing it would do, and whether it is on', () => {
		assert.equal(viewAxesToggle(false).pressed, false);
		assert.match(viewAxesToggle(false).title, /^Mostrar/);
		assert.equal(viewAxesToggle(true).pressed, true);
		assert.match(viewAxesToggle(true).title, /^Ocultar/);
	});
});

describe('viewSensorCards', () => {
	const stream = { id: 7, name: 'imu0', model: 'MPU6050', fields: [], payloadSize: 0 };
	const sample = {
		timeUs: 1_000_000,
		rawValues: {},
		siValues: { a_g: 1.5, saturated: 1 }
	};

	test('a sensor without a sample yet says so', () => {
		const flight = flightWithSensor({ stream, samples: [sample] });
		const [card] = viewSensorCards(flight, 999_999);

		assert.equal(card?.title, 'IMU');
		assert.deepEqual(card?.readings, []);
		assert.equal(card?.note, 'Todavía sin datos');
	});

	test('writes the SI values with their units, and a missing one as a dash', () => {
		const flight = flightWithSensor({ stream, samples: [sample] });
		const readings = viewSensorCards(flight, 1_000_000)[0]?.readings ?? [];
		const valueOf = (label: string) => readings.find((row) => row.label === label)?.value;

		assert.equal(valueOf('Acel. total'), '1,50 g');
		assert.equal(valueOf('Saturado'), 'sí');
		assert.equal(valueOf('Giro x'), '—');
	});

	test('warns only once the sample is more than 2 s old', () => {
		const flight = flightWithSensor({ stream, samples: [sample] });

		const fresh = viewSensorCards(flight, 3_000_000)[0];
		assert.equal(fresh?.noteWarning, false);
		assert.equal(fresh?.note, 'Muestra de 1,000 s');

		const stale = viewSensorCards(flight, 3_000_001)[0];
		assert.equal(stale?.noteWarning, true);
		assert.equal(stale?.note, 'Sin datos nuevos desde hace 2,0 s');
	});

	test('a model without a conversion shows its raw values, without the time', () => {
		const rawStream = {
			id: 8,
			name: 'custom0',
			model: 'UNKNOWN',
			fields: [{ name: 't' }, { name: 'count' }],
			payloadSize: 0
		} as unknown as SensorTrack['stream'];
		const flight = flightWithSensor({
			stream: rawStream,
			samples: [{ timeUs: 0, rawValues: { t: 0, count: 42 }, siValues: {} }]
		});
		const [card] = viewSensorCards(flight, 0);

		assert.equal(card?.title, 'custom0');
		assert.deepEqual(card?.readings, [{ label: 'count', value: '42' }]);
	});
});

describe('viewTimeline', () => {
	const transition = { stateIndex: 1, label: 'ARMED', reason: '' };

	test('rounds its end up, so that the slider reaches the end of the flight', () => {
		const flight = {
			startUs: 1_000_000,
			endUs: 1_250_000,
			transitions: []
		} as unknown as Flight;
		const timeline = viewTimeline(flight, 1_000_000);

		assert.equal(timeline.min, 1_000_000);
		assert.equal(timeline.max, 1_300_000);
	});

	test('places each mark along its range', () => {
		const flight = {
			startUs: 1_000_000,
			endUs: 2_000_000,
			transitions: [{ ...transition, timeUs: 1_250_000 }]
		} as unknown as Flight;

		assert.deepEqual(viewTimeline(flight, 1_000_000).marks, [
			{ position: 0.25, title: 'ARMED · 1,25 s' }
		]);
	});

	test('a flight of a single moment keeps its marks at the start', () => {
		const flight = {
			startUs: 1_000_000,
			endUs: 1_000_000,
			transitions: [{ ...transition, timeUs: 1_000_000 }]
		} as unknown as Flight;

		assert.equal(viewTimeline(flight, 1_000_000).marks[0]?.position, 0);
	});
});

describe('the rest of the page', () => {
	test('the toggle offers the opposite of what is happening', () => {
		assert.equal(viewPlaybackToggle(true).title, 'Pausar');
		assert.equal(viewPlaybackToggle(false).title, 'Reproducir');
	});

	test('the clock shows the moment and the end of the flight', () => {
		assert.equal(viewClock(fixtureFlight('minimal'), 1_020_000), '1,02 s / 1,04 s');
	});

	test('reports the damage of a log, and only of a damaged one', () => {
		assert.equal(viewLogDamage(fixtureFlight('minimal')), undefined);
		assert.match(viewLogDamage(fixtureFlight('corrupt')) ?? '', /18 bytes descartados/);
		assert.match(viewLogDamage(fixtureFlight('truncated')) ?? '', /9 bytes incompletos/);
	});

	test('warns about a log in an older format version, and only about that', () => {
		const olderBytes = new Uint8Array(readFileSync(join(FIXTURES, 'minimal.BIN')));
		olderBytes[4] = 0;

		assert.equal(viewLogVersion(fixtureFlight('minimal')), undefined);
		assert.match(
			viewLogVersion(reconstructFlight(olderBytes)) ?? '',
			/versión anterior.*\(0; este visor lee la 1\)/
		);
	});

	test('a simulated log is marked as such, and a real one names its board', () => {
		const withFirmware = (fw: unknown) => ({ header: { json: { fw } } }) as unknown as Flight;

		assert.deepEqual(viewFlightOrigin(withFirmware({ target: 'sim', git: 'abc' })), {
			badge: 'Vuelo Simulado',
			details: 'abc'
		});
		assert.deepEqual(viewFlightOrigin(withFirmware({ target: 'pico2', git: 'abc' })), {
			badge: undefined,
			details: 'pico2 · abc'
		});
		assert.deepEqual(viewFlightOrigin(withFirmware(undefined)), { badge: undefined, details: '' });
	});
});
