import {
	Box3,
	BufferGeometry,
	Color,
	DirectionalLight,
	Float32BufferAttribute,
	Group,
	HemisphereLight,
	LineBasicMaterial,
	LineSegments,
	Mesh,
	MeshStandardMaterial,
	PerspectiveCamera,
	Quaternion,
	Scene,
	Sprite,
	Vector3,
	WebGLRenderer
} from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';

import { colors } from '../../styles/colors.ts';
import { buildRocketAxes } from './rocketAxes.ts';
import { buildRocketLabel } from './rocketLabel.ts';
import { buildRocket, DEFAULT_ROCKET, groundClearanceM } from './rocketModel.ts';

const BACKGROUND_COLOR = colors['grayscale-50'];

const PAD_GRID_SIZE_M = 20;
const PAD_GRID_DIVISIONS = 20;
const PAD_GRID_COLOR = colors['grayscale-100'];
const FIELD_GRID_SIZE_M = 2000;
const FIELD_GRID_DIVISIONS = 40;
const FIELD_GRID_COLOR = colors['grayscale-500'];

const CAMERA_FOV_DEG = 40;
const CAMERA_NEAR_M = 0.05;
const CAMERA_FAR_M = 5000;
const CAMERA_MAX_DISTANCE_M = 500;
const MAX_PIXEL_RATIO = 2;

const SKY_LIGHT_COLOR = colors['grayscale-white'];
const GROUND_LIGHT_COLOR = colors['grayscale-600'];
const SKY_LIGHT_INTENSITY = 1.5;
const SUN_LIGHT_COLOR = colors['grayscale-white'];
const SUN_LIGHT_INTENSITY = 2.5;

const RULER_OFFSET_M = 0.8;
const RULER_MARGIN_M = 50;
const RULER_MINOR_STEP_M = 1;
const RULER_MINOR_TICK_M = 0.08;
const RULER_MAJOR_EVERY = 10;
const RULER_MAJOR_TICK_M = 0.3;
const RULER_COLOR = colors['grayscale-600'];

/** The scene uses the axes of the world frame of the log: z points up */
const UP = new Vector3(0, 0, 1);

/** The rocket on the screen */
export type RocketScene = {
	/**
	 * Moves the rocket to an altitude over the rail, with `attitude` rotating the body frame to the
	 * world frame. The camera moves up and down with it, so it stays in view at any altitude.
	 */
	setPose: (altitudeM: number, attitude: Quaternion) => void;
	/** Shows or hides the axes of the body frame, on the middle of the rocket */
	setAxesVisible: (visible: boolean) => void;
	/** Stops drawing and frees the resources */
	destroy: () => void;
};

/**
 * Lines from the x, y and z of both of their ends.
 *
 * Long lines must be split into short ones: a line that passes behind the camera can disappear whole
 * on some renderers, even the part in front of it.
 */
function buildLines(vertices: Array<number>, color: string): LineSegments {
	const geometry = new BufferGeometry();
	geometry.setAttribute('position', new Float32BufferAttribute(vertices, 3));

	return new LineSegments(geometry, new LineBasicMaterial({ color }));
}

/**
 * A ruler that stands next to the rocket: with the camera following the rocket, it is what shows that
 * it moves when the ground is out of sight.
 */
function buildRuler(heightM: number): LineSegments {
	const vertices: Array<number> = [];

	for (let tick = 0; tick * RULER_MINOR_STEP_M <= heightM; tick++) {
		const z = tick * RULER_MINOR_STEP_M;
		const tickLengthM = tick % RULER_MAJOR_EVERY === 0 ? RULER_MAJOR_TICK_M : RULER_MINOR_TICK_M;

		vertices.push(RULER_OFFSET_M, 0, z, RULER_OFFSET_M + tickLengthM, 0, z);
		vertices.push(RULER_OFFSET_M, 0, z, RULER_OFFSET_M, 0, z + RULER_MINOR_STEP_M);
	}

	return buildLines(vertices, RULER_COLOR);
}

/** A square grid on the ground, centered on the origin */
function buildGrid(sizeM: number, divisions: number, color: string): LineSegments {
	const vertices: Array<number> = [];
	const coordinateOf = (index: number) => (index / divisions - 0.5) * sizeM;

	for (let line = 0; line <= divisions; line++) {
		for (let cell = 0; cell < divisions; cell++) {
			const lineAt = coordinateOf(line);
			const cellStart = coordinateOf(cell);
			const cellEnd = coordinateOf(cell + 1);

			vertices.push(lineAt, cellStart, 0, lineAt, cellEnd, 0);
			vertices.push(cellStart, lineAt, 0, cellEnd, lineAt, 0);
		}
	}

	return buildLines(vertices, color);
}

/** Frees what the scene holds in the GPU */
function disposeScene(scene: Scene): void {
	scene.traverse((object) => {
		if (!(object instanceof Mesh || object instanceof LineSegments || object instanceof Sprite)) {
			return;
		}

		(object.geometry as BufferGeometry).dispose();

		const material = object.material as MeshStandardMaterial;
		material.map?.dispose();
		material.dispose();
	});
}

/**
 * Draws the rocket on a canvas until it is destroyed, following the size of the canvas as it changes.
 * The camera orbits with the mouse, and `maxAltitudeM` sizes the ruler.
 *
 * Throws if the browser cannot create a WebGL context.
 */
export function createRocketScene(canvas: HTMLCanvasElement, maxAltitudeM: number): RocketScene {
	const renderer = new WebGLRenderer({ canvas, antialias: true });
	renderer.setPixelRatio(Math.min(window.devicePixelRatio, MAX_PIXEL_RATIO));

	const scene = new Scene();
	scene.background = new Color(BACKGROUND_COLOR);
	scene.add(buildGrid(PAD_GRID_SIZE_M, PAD_GRID_DIVISIONS, PAD_GRID_COLOR));
	scene.add(buildGrid(FIELD_GRID_SIZE_M, FIELD_GRID_DIVISIONS, FIELD_GRID_COLOR));
	scene.add(buildRuler(maxAltitudeM + RULER_MARGIN_M));

	const skyLight = new HemisphereLight(SKY_LIGHT_COLOR, GROUND_LIGHT_COLOR, SKY_LIGHT_INTENSITY);
	skyLight.position.copy(UP);
	scene.add(skyLight);

	const sunLight = new DirectionalLight(SUN_LIGHT_COLOR, SUN_LIGHT_INTENSITY);
	sunLight.position.set(2, -1.5, 3);
	scene.add(sunLight);

	// The rocket turns around its middle, not around its tail
	const rocket = buildRocket();
	rocket.add(buildRocketLabel(DEFAULT_ROCKET));
	const rocketMiddle = new Box3().setFromObject(rocket).getCenter(new Vector3());
	rocket.position.sub(rocketMiddle);

	const pivot = new Group();
	pivot.add(rocket);

	const axes = buildRocketAxes();
	pivot.add(axes);

	pivot.position.z = groundClearanceM(DEFAULT_ROCKET, 1);
	scene.add(pivot);

	const camera = new PerspectiveCamera(CAMERA_FOV_DEG, 1, CAMERA_NEAR_M, CAMERA_FAR_M);
	camera.up.copy(UP);
	camera.position.set(1.4, -1.8, pivot.position.z + 0.5);

	const controls = new OrbitControls(camera, canvas);
	controls.target.copy(pivot.position);
	controls.enableDamping = true;
	controls.maxDistance = CAMERA_MAX_DISTANCE_M;

	const resizeObserver = new ResizeObserver(() => {
		const { clientWidth: width, clientHeight: height } = canvas;
		if (width === 0 || height === 0) return;

		renderer.setSize(width, height, false);
		camera.aspect = width / height;
		camera.updateProjectionMatrix();
	});
	resizeObserver.observe(canvas);

	renderer.setAnimationLoop(() => {
		controls.update();
		renderer.render(scene, camera);
	});

	const noseDirection = new Vector3();

	return {
		setPose(altitudeM, attitude) {
			pivot.quaternion.copy(attitude);

			const noseUp = noseDirection.copy(UP).applyQuaternion(attitude).z;
			const nextZ = altitudeM + groundClearanceM(DEFAULT_ROCKET, noseUp);
			const deltaZ = nextZ - pivot.position.z;

			pivot.position.z = nextZ;
			camera.position.z += deltaZ;
			controls.target.z += deltaZ;
		},
		setAxesVisible(visible) {
			axes.visible = visible;
		},
		destroy() {
			renderer.setAnimationLoop(null);
			resizeObserver.disconnect();
			controls.dispose();
			disposeScene(scene);
			renderer.dispose();
		}
	};
}
