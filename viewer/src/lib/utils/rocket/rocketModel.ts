import {
	CylinderGeometry,
	ExtrudeGeometry,
	Group,
	LatheGeometry,
	Mesh,
	MeshStandardMaterial,
	Shape,
	Vector2
} from 'three';

import { colors } from '../../styles/colors.ts';

/** Dimensions of the rocket, in meters */
export type RocketShape = {
	bodyRadiusM: number;
	bodyLengthM: number;
	noseLengthM: number;
	finCount: number;
	/** Length of the fin where it meets the body */
	finRootM: number;
	/** Length of the fin at its outer edge */
	finTipM: number;
	/** How far the fin sticks out of the body */
	finSpanM: number;
	finThicknessM: number;
};

/** A ring painted around the body, between two fractions of its length measured from its base */
type RocketBand = {
	startFraction: number;
	endFraction: number;
	color: string;
};

/** The proportions of the Argentum I, taken by eye from a photo of it */
export const DEFAULT_ROCKET: RocketShape = {
	bodyRadiusM: 0.033,
	bodyLengthM: 1.14,
	noseLengthM: 0.224,
	finCount: 4,
	finRootM: 0.083,
	finTipM: 0.037,
	finSpanM: 0.047,
	finThicknessM: 0.004
};

const ROUND_SEGMENTS = 48;
const NOSE_PROFILE_SEGMENTS = 24;
const ROUGHNESS = 0.5;

const BODY_COLOR = colors['rocket-livery-blue'];
const FIN_STRIPE_COLOR = colors['rocket-livery-yellow'];

const BANDS: Array<RocketBand> = [
	{ startFraction: 0.974, endFraction: 1, color: colors['rocket-livery-yellow'] },
	{ startFraction: 0.303, endFraction: 0.317, color: colors['grayscale-white'] },
	{ startFraction: 0.136, endFraction: 0.152, color: colors['grayscale-white'] }
];

/** How far a band stands off the tube, just enough to be drawn over it */
const BAND_OFFSET_M = 0.0004;

/** Where the stripe of a fin runs, as fractions of its span measured from the body */
const FIN_STRIPE_START_FRACTION = 0.19;
const FIN_STRIPE_END_FRACTION = 0.47;

/** The stripe is thicker than its fin, so that it shows on both of its faces */
const FIN_STRIPE_THICKNESS_FACTOR = 1.25;

/** Three.js builds its round figures along Y. This turn takes its +Y to +Z, the axis of the rocket */
const Y_TO_Z = Math.PI / 2;

/**
 * How high the middle of the rocket is, in meters, when its lowest point touches the ground.
 *
 * `noseUp` is how much the nose points up: 1 upright, 0 lying down and -1 upside down.
 */
export function groundClearanceM(shape: RocketShape, noseUp: number): number {
	const halfLengthM = (shape.bodyLengthM + shape.noseLengthM) / 2;
	const reachM = shape.bodyRadiusM - shape.finThicknessM + shape.finSpanM;

	return halfLengthM * Math.abs(noseUp) + reachM * Math.sqrt(Math.max(1 - noseUp * noseUp, 0));
}

/**
 * A tangent ogive, from its base on z = 0 to its tip: an arc of a circle that leaves the tube without
 * a corner, which is the rounded point a cone would not give.
 */
function buildNoseGeometry(shape: RocketShape): LatheGeometry {
	const { bodyRadiusM, noseLengthM } = shape;
	const arcRadiusM = (bodyRadiusM * bodyRadiusM + noseLengthM * noseLengthM) / (2 * bodyRadiusM);

	const profile = Array.from({ length: NOSE_PROFILE_SEGMENTS + 1 }, (_, segment) => {
		const heightM = (noseLengthM * segment) / NOSE_PROFILE_SEGMENTS;
		const radiusM = Math.sqrt(arcRadiusM ** 2 - heightM ** 2) - (arcRadiusM - bodyRadiusM);

		return new Vector2(Math.max(radiusM, 0), heightM);
	});

	return new LatheGeometry(profile, ROUND_SEGMENTS).rotateX(Y_TO_Z);
}

/**
 * A flat figure given as points of a fin lying on the XZ plane, with x going out of the body and z
 * along it. It is centered on Y.
 */
function buildFinPlateGeometry(outline: Array<Vector2>, thicknessM: number): ExtrudeGeometry {
	const geometry = new ExtrudeGeometry(new Shape(outline), {
		depth: thicknessM,
		bevelEnabled: false
	});
	geometry.translate(0, 0, -thicknessM / 2);
	geometry.rotateX(Y_TO_Z);

	return geometry;
}

/**
 * A fin: its root is on the Z axis, starting at z = 0, its front edge falls in a diagonal towards the
 * outer edge, at x = span, and its back edge is level with the base of the rocket.
 */
function buildFinGeometry(shape: RocketShape): ExtrudeGeometry {
	return buildFinPlateGeometry(
		[
			new Vector2(0, 0),
			new Vector2(0, shape.finRootM),
			new Vector2(shape.finSpanM, shape.finTipM),
			new Vector2(shape.finSpanM, 0)
		],
		shape.finThicknessM
	);
}

/** The stripe of a fin, running along the rocket from the back edge of the fin to its front edge */
function buildFinStripeGeometry(shape: RocketShape): ExtrudeGeometry {
	const frontEdgeM = (fraction: number) =>
		shape.finRootM + (shape.finTipM - shape.finRootM) * fraction;

	return buildFinPlateGeometry(
		[
			new Vector2(shape.finSpanM * FIN_STRIPE_START_FRACTION, 0),
			new Vector2(
				shape.finSpanM * FIN_STRIPE_START_FRACTION,
				frontEdgeM(FIN_STRIPE_START_FRACTION)
			),
			new Vector2(shape.finSpanM * FIN_STRIPE_END_FRACTION, frontEdgeM(FIN_STRIPE_END_FRACTION)),
			new Vector2(shape.finSpanM * FIN_STRIPE_END_FRACTION, 0)
		],
		shape.finThicknessM * FIN_STRIPE_THICKNESS_FACTOR
	);
}

function buildBand(shape: RocketShape, band: RocketBand): Mesh {
	const radiusM = shape.bodyRadiusM + BAND_OFFSET_M;
	const lengthM = (band.endFraction - band.startFraction) * shape.bodyLengthM;

	const mesh = new Mesh(
		new CylinderGeometry(radiusM, radiusM, lengthM, ROUND_SEGMENTS, 1, true).rotateX(Y_TO_Z),
		new MeshStandardMaterial({ color: band.color, roughness: ROUGHNESS })
	);
	mesh.name = 'band';
	mesh.position.z = ((band.startFraction + band.endFraction) / 2) * shape.bodyLengthM;

	return mesh;
}

/**
 * The rocket built from simple figures: a tube with its bands, an ogive on top and fins around its
 * base. It leaves out what is written on the tube, which is `buildRocketLabel`'s.
 *
 * It stands on z = 0, with its axis on Z and its nose towards +Z, as in the log's body frame.
 */
export function buildRocket(shape: RocketShape = DEFAULT_ROCKET): Group {
	const rocket = new Group();

	const body = new Mesh(
		new CylinderGeometry(
			shape.bodyRadiusM,
			shape.bodyRadiusM,
			shape.bodyLengthM,
			ROUND_SEGMENTS
		).rotateX(Y_TO_Z),
		new MeshStandardMaterial({ color: BODY_COLOR, roughness: ROUGHNESS })
	);
	body.name = 'body';
	body.position.z = shape.bodyLengthM / 2;
	rocket.add(body);

	for (const band of BANDS) rocket.add(buildBand(shape, band));

	const nose = new Mesh(
		buildNoseGeometry(shape),
		new MeshStandardMaterial({ color: BODY_COLOR, roughness: ROUGHNESS })
	);
	nose.name = 'nose';
	nose.position.z = shape.bodyLengthM;
	rocket.add(nose);

	const finGeometry = buildFinGeometry(shape);
	const finMaterial = new MeshStandardMaterial({ color: BODY_COLOR, roughness: ROUGHNESS });
	const stripeGeometry = buildFinStripeGeometry(shape);
	const stripeMaterial = new MeshStandardMaterial({
		color: FIN_STRIPE_COLOR,
		roughness: ROUGHNESS
	});

	// The root goes slightly inside the tube, so that its curve leaves no gap
	const finRadiusM = shape.bodyRadiusM - shape.finThicknessM;

	for (let finIndex = 0; finIndex < shape.finCount; finIndex++) {
		const angle = (2 * Math.PI * finIndex) / shape.finCount;
		const fin = new Mesh(finGeometry, finMaterial);

		fin.name = 'fin';
		fin.rotation.z = angle;
		fin.position.set(finRadiusM * Math.cos(angle), finRadiusM * Math.sin(angle), 0);

		const stripe = new Mesh(stripeGeometry, stripeMaterial);
		stripe.name = 'fin-stripe';
		fin.add(stripe);

		rocket.add(fin);
	}

	return rocket;
}
