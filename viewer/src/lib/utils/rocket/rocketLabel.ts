import { CanvasTexture, CylinderGeometry, Mesh, MeshStandardMaterial, SRGBColorSpace } from 'three';

import { colors } from '../../styles/colors.ts';
import type { RocketShape } from './rocketModel.ts';

const LABEL_TEXT = 'ARGENTUM I';
const LABEL_COLOR = colors['grayscale-white'];
const LABEL_FONT_FAMILY = 'Arial, Helvetica, sans-serif';

/** Where the text runs, as fractions of the length of the body measured from its base */
const LABEL_START_FRACTION = 0.354;
const LABEL_END_FRACTION = 0.814;

/** How far around the tube the label goes. The text only takes the middle of it */
const LABEL_ARC_RAD = Math.PI;

/** Height of the letters, as a fraction of the diameter of the tube */
const LETTER_HEIGHT_FRACTION = 0.55;

/** The letters of the photo are wider than those of any font at hand */
const LETTER_WIDTH_STRETCH = 1.7;

/** Height of a capital letter, as a fraction of the size of its font */
const CAPITAL_HEIGHT_FRACTION = 0.72;

/** Faces the camera when the flight opens, between two fins */
const LABEL_FACING_RAD = Math.PI / 4;

/** How far the label stands off the tube, just enough to be drawn over it */
const LABEL_OFFSET_M = 0.0004;

const LABEL_ROUND_SEGMENTS = 24;
const ROUGHNESS = 0.5;

/** Pixels of the texture along the length of the text */
const TEXTURE_LENGTH_PX = 2048;

/** Three.js builds its round figures along Y. This turn takes its +Y to +Z, the axis of the rocket */
const Y_TO_Z = Math.PI / 2;

/**
 * The text on a canvas as large as the label is on the tube, running upwards along the rocket with
 * the tops of its letters towards the left. The space between its letters makes it fill its length.
 */
function drawLabel(widthPx: number, heightPx: number, letterHeightPx: number): HTMLCanvasElement {
	const canvas = document.createElement('canvas');
	canvas.width = widthPx;
	canvas.height = heightPx;

	const context = canvas.getContext('2d');
	if (!context) throw new Error('the browser cannot draw on a canvas');

	context.font = `bold ${letterHeightPx / CAPITAL_HEIGHT_FRACTION}px ${LABEL_FONT_FAMILY}`;
	context.fillStyle = LABEL_COLOR;
	context.textBaseline = 'middle';

	const textLengthPx = heightPx / LETTER_WIDTH_STRETCH;
	const spacingPx =
		(textLengthPx - context.measureText(LABEL_TEXT).width) / (LABEL_TEXT.length - 1);
	context.letterSpacing = `${spacingPx}px`;

	context.translate(widthPx / 2, heightPx);
	context.rotate(-Math.PI / 2);
	context.scale(LETTER_WIDTH_STRETCH, 1);
	context.fillText(LABEL_TEXT, 0, 0);

	return canvas;
}

/**
 * The name of the rocket, written on a piece of tube that goes around the body and is transparent
 * outside of its letters. Apart from `buildRocket` because it needs a browser to be drawn.
 */
export function buildRocketLabel(shape: RocketShape): Mesh {
	const radiusM = shape.bodyRadiusM + LABEL_OFFSET_M;
	const lengthM = (LABEL_END_FRACTION - LABEL_START_FRACTION) * shape.bodyLengthM;
	const arcLengthM = radiusM * LABEL_ARC_RAD;
	const pixelsPerM = TEXTURE_LENGTH_PX / lengthM;

	const texture = new CanvasTexture(
		drawLabel(
			Math.round(arcLengthM * pixelsPerM),
			TEXTURE_LENGTH_PX,
			2 * shape.bodyRadiusM * LETTER_HEIGHT_FRACTION * pixelsPerM
		)
	);
	texture.colorSpace = SRGBColorSpace;

	const label = new Mesh(
		new CylinderGeometry(
			radiusM,
			radiusM,
			lengthM,
			LABEL_ROUND_SEGMENTS,
			1,
			true,
			LABEL_FACING_RAD - LABEL_ARC_RAD / 2,
			LABEL_ARC_RAD
		).rotateX(Y_TO_Z),
		new MeshStandardMaterial({ map: texture, transparent: true, roughness: ROUGHNESS })
	);
	label.name = 'label';
	label.position.z = ((LABEL_START_FRACTION + LABEL_END_FRACTION) / 2) * shape.bodyLengthM;

	return label;
}
