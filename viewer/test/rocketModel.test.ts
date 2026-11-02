import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { Box3, type Mesh, type Object3D } from 'three';

import { AXIS_LENGTH_M, buildAxisArrows } from '../src/lib/utils/rocket/rocketAxes.ts';
import {
	buildRocket,
	DEFAULT_ROCKET,
	groundClearanceM
} from '../src/lib/utils/rocket/rocketModel.ts';

function parts(rocket: Object3D, name: string): Array<Object3D> {
	return rocket.children.filter((child) => child.name === name);
}

describe('groundClearanceM', () => {
	const { bodyLengthM, noseLengthM, bodyRadiusM, finThicknessM, finSpanM } = DEFAULT_ROCKET;

	test('is half the rocket when it is upright or upside down', () => {
		assert.ok(
			Math.abs(groundClearanceM(DEFAULT_ROCKET, 1) - (bodyLengthM + noseLengthM) / 2) < 1e-9
		);
		assert.ok(
			Math.abs(groundClearanceM(DEFAULT_ROCKET, -1) - (bodyLengthM + noseLengthM) / 2) < 1e-9
		);
	});

	test('is the reach of the fins when it is lying down', () => {
		assert.ok(
			Math.abs(groundClearanceM(DEFAULT_ROCKET, 0) - (bodyRadiusM - finThicknessM + finSpanM)) <
				1e-9
		);
	});
});

describe('buildAxisArrows', () => {
	const arrows = buildAxisArrows();
	const extentOf = (name: string) => new Box3().setFromObject(arrows.getObjectByName(name)!);

	test('each arrow leaves the origin along its axis of the body frame', () => {
		for (const [name, axisIndex] of [
			['x', 0],
			['y', 1],
			['z', 2]
		] as const) {
			const { min, max } = extentOf(name);

			assert.ok(Math.abs(max.getComponent(axisIndex) - AXIS_LENGTH_M) < 1e-6);
			assert.ok(Math.abs(min.getComponent(axisIndex)) < 1e-6);
		}
	});

	test('reaches past both ends of the rocket', () => {
		assert.ok(AXIS_LENGTH_M > groundClearanceM(DEFAULT_ROCKET, 1));
	});
});

describe('buildRocket', () => {
	test('has a tube, its bands, a nose and every fin', () => {
		const rocket = buildRocket();
		assert.equal(parts(rocket, 'body').length, 1);
		assert.equal(parts(rocket, 'band').length, 3);
		assert.equal(parts(rocket, 'nose').length, 1);
		assert.equal(parts(rocket, 'fin').length, DEFAULT_ROCKET.finCount);
		assert.equal(parts(buildRocket({ ...DEFAULT_ROCKET, finCount: 3 }), 'fin').length, 3);
	});

	test('stands on the ground with its nose towards +z', () => {
		const box = new Box3().setFromObject(buildRocket());
		assert.ok(Math.abs(box.min.z) < 1e-6);
		assert.ok(
			Math.abs(box.max.z - (DEFAULT_ROCKET.bodyLengthM + DEFAULT_ROCKET.noseLengthM)) < 1e-6
		);
		const nose = new Box3().setFromObject(parts(buildRocket(), 'nose')[0] as Object3D);
		assert.ok(Math.abs(nose.min.z - DEFAULT_ROCKET.bodyLengthM) < 1e-6);
	});

	test('the nose curves from the tube to a point', () => {
		const { bodyRadiusM, noseLengthM } = DEFAULT_ROCKET;
		const nose = parts(buildRocket(), 'nose')[0] as Mesh;
		const position = nose.geometry.getAttribute('position');

		const radiusNear = (heightM: number) => {
			let closest = 0;
			for (let i = 0; i < position.count; i++) {
				if (Math.abs(position.getZ(i) - heightM) < Math.abs(position.getZ(closest) - heightM)) {
					closest = i;
				}
			}
			return Math.hypot(position.getX(closest), position.getY(closest));
		};

		assert.ok(Math.abs(radiusNear(0) - bodyRadiusM) < 1e-6);
		assert.ok(radiusNear(noseLengthM) < 1e-6, `radius ${radiusNear(noseLengthM)} at the tip`);
		// A cone would have half the radius of the tube halfway up
		assert.ok(radiusNear(noseLengthM / 2) > 0.6 * bodyRadiusM);
	});

	test('the bands go around the tube, within its length', () => {
		const { bodyRadiusM, bodyLengthM } = DEFAULT_ROCKET;
		for (const band of parts(buildRocket(), 'band')) {
			const box = new Box3().setFromObject(band);
			assert.ok(box.max.x > bodyRadiusM && -box.min.x > bodyRadiusM);
			assert.ok(box.min.z > 0);
			assert.ok(box.max.z < bodyLengthM + 1e-6);
		}
	});

	test('fins stick out evenly around its axis', () => {
		const { bodyRadiusM, finThicknessM, finSpanM } = DEFAULT_ROCKET;
		const reachM = bodyRadiusM - finThicknessM + finSpanM;
		const box = new Box3().setFromObject(buildRocket());
		for (const value of [box.max.x, -box.min.x, box.max.y, -box.min.y]) {
			assert.ok(Math.abs(value - reachM) < 1e-6, `reach ${value}`);
		}
	});

	test('each fin starts at the tube, goes outwards and sits at the base', () => {
		const { bodyRadiusM, finRootM } = DEFAULT_ROCKET;
		for (const fin of parts(buildRocket(), 'fin')) {
			const box = new Box3().setFromObject(fin);
			const farthestM = Math.max(
				Math.abs(box.min.x),
				Math.abs(box.max.x),
				Math.abs(box.min.y),
				Math.abs(box.max.y)
			);
			assert.ok(farthestM > bodyRadiusM);
			assert.ok(Math.hypot(fin.position.x, fin.position.y) < bodyRadiusM);
			assert.ok(Math.abs(box.min.z) < 1e-6);
			assert.ok(Math.abs(box.max.z - finRootM) < 1e-6);
		}
	});

	test('each fin has a stripe within its outline, from its back edge to its front edge', () => {
		const { finRootM, finSpanM } = DEFAULT_ROCKET;
		const fin = parts(buildRocket(), 'fin')[0] as Mesh;
		const stripe = fin.children.find((child) => child.name === 'fin-stripe') as Mesh;

		stripe.geometry.computeBoundingBox();
		const box = stripe.geometry.boundingBox as Box3;

		assert.ok(box.min.x > 0 && box.max.x < finSpanM);
		assert.ok(Math.abs(box.min.z) < 1e-6);
		assert.ok(box.max.z > 0 && box.max.z < finRootM);
	});
});
