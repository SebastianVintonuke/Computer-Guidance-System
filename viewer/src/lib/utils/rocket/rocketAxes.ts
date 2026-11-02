import {
	CanvasTexture,
	ConeGeometry,
	CylinderGeometry,
	Group,
	Mesh,
	MeshBasicMaterial,
	Quaternion,
	Sprite,
	SpriteMaterial,
	SRGBColorSpace,
	Vector3
} from 'three';

import { colors } from '../../styles/colors.ts';

/** Just past the nose, 0.68 m away from the middle of the rocket, leaving its label in the initial view */
export const AXIS_LENGTH_M = 0.7;
const SHAFT_RADIUS_M = 0.006;
const HEAD_LENGTH_M = 0.07;
const HEAD_RADIUS_M = 0.02;
const ROUND_SEGMENTS = 16;

const LABEL_SIZE_M = 0.12;
const LABEL_GAP_M = 0.05;
const LABEL_SIZE_PX = 128;
const LABEL_FONT = 'bold 96px Roboto, sans-serif';
const LABEL_COLOR = colors['grayscale-950'];

/** Drawn after the rocket, which they would otherwise be hidden inside of */
const RENDER_ORDER_ON_TOP = 1;

/** The geometries of three.js stand along their y */
const GEOMETRY_AXIS = new Vector3(0, 1, 0);

const AXES = [
	{ name: 'x', direction: new Vector3(1, 0, 0), color: colors['fiuba-custom-palette-7'] },
	{ name: 'y', direction: new Vector3(0, 1, 0), color: colors['fiuba-custom-palette-6'] },
	{ name: 'z', direction: new Vector3(0, 0, 1), color: colors['fiuba-custom-palette-4'] }
];

/** An arrow from the origin along a direction, seen through whatever is in front of it */
function buildAxisArrow(direction: Vector3, color: string): Group {
	const material = new MeshBasicMaterial({ color, depthTest: false, depthWrite: false });
	const shaftLengthM = AXIS_LENGTH_M - HEAD_LENGTH_M;

	const shaftGeometry = new CylinderGeometry(
		SHAFT_RADIUS_M,
		SHAFT_RADIUS_M,
		shaftLengthM,
		ROUND_SEGMENTS
	);
	shaftGeometry.translate(0, shaftLengthM / 2, 0);

	const headGeometry = new ConeGeometry(HEAD_RADIUS_M, HEAD_LENGTH_M, ROUND_SEGMENTS);
	headGeometry.translate(0, AXIS_LENGTH_M - HEAD_LENGTH_M / 2, 0);

	const arrow = new Group();
	for (const geometry of [shaftGeometry, headGeometry]) {
		const part = new Mesh(geometry, material);
		part.renderOrder = RENDER_ORDER_ON_TOP;
		arrow.add(part);
	}
	arrow.quaternion.copy(new Quaternion().setFromUnitVectors(GEOMETRY_AXIS, direction));

	return arrow;
}

/** One arrow per axis of the body frame, by the name of the axis */
export function buildAxisArrows(): Group {
	const arrows = new Group();

	for (const { name, direction, color } of AXES) {
		const arrow = buildAxisArrow(direction, color);
		arrow.name = name;
		arrows.add(arrow);
	}

	return arrows;
}

/** The name of an axis, which always faces the camera */
function buildAxisLabel(name: string, direction: Vector3): Sprite {
	const canvas = document.createElement('canvas');
	canvas.width = LABEL_SIZE_PX;
	canvas.height = LABEL_SIZE_PX;

	const context = canvas.getContext('2d');
	if (!context) throw new Error('the browser cannot draw on a canvas');

	const texture = new CanvasTexture(canvas);
	texture.colorSpace = SRGBColorSpace;

	const draw = () => {
		context.clearRect(0, 0, LABEL_SIZE_PX, LABEL_SIZE_PX);
		context.font = LABEL_FONT;
		context.fillStyle = LABEL_COLOR;
		context.textAlign = 'center';
		context.textBaseline = 'middle';
		context.fillText(name, LABEL_SIZE_PX / 2, LABEL_SIZE_PX / 2);
		texture.needsUpdate = true;
	};

	// A canvas does not wait for a font that the page has not needed yet
	draw();
	void document.fonts.load(LABEL_FONT).then(draw);

	const label = new Sprite(
		new SpriteMaterial({ map: texture, depthTest: false, depthWrite: false })
	);
	label.renderOrder = RENDER_ORDER_ON_TOP;
	label.scale.setScalar(LABEL_SIZE_M);
	label.position.copy(direction).multiplyScalar(AXIS_LENGTH_M + LABEL_GAP_M);

	return label;
}

/**
 * The axes of the body frame with their names, hidden until asked for.
 *
 * Added to what turns with the rocket, they are the axes that the readings of its IMU refer to.
 */
export function buildRocketAxes(): Group {
	const axes = new Group();
	axes.add(buildAxisArrows());

	for (const { name, direction } of AXES) axes.add(buildAxisLabel(name, direction));

	axes.visible = false;

	return axes;
}
