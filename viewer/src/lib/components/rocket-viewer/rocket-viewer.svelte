<script lang="ts" module>
	import type { Quaternion } from 'three';

	import type { HandlerParachuteIcon } from '$lib/components/parachute-icon/parachute-icon.svelte';

	export type HandlerRocketViewer = {
		altitudeM: number;
		/** Rotates the body frame to the world frame */
		attitude: Quaternion;
		/** Highest altitude it will reach, read once when the viewer opens */
		maxAltitudeM: number;
		/** What the readout in the corner is about */
		readoutLabel: string;
		readoutValue: string;
		/** Whether the axes of the body frame are drawn over the rocket */
		axesVisible: boolean;
		/** Shown under the readout, left out while no parachute is active */
		parachute?: HandlerParachuteIcon;
		/** Shown instead of the rocket by a browser that cannot draw it */
		unsupportedText: string;
	};
</script>

<script lang="ts">
	import { onMount } from 'svelte';

	import ParachuteIcon from '$lib/components/parachute-icon/parachute-icon.svelte';
	import { createRocketScene, type RocketScene } from '$lib/utils/rocket/rocketScene';

	import './rocket-viewer.scss';

	let { handler }: { handler: HandlerRocketViewer } = $props();

	let canvasElement: HTMLCanvasElement;
	let scene = $state.raw<RocketScene>();
	let unsupported = $state(false);

	onMount(() => {
		try {
			scene = createRocketScene(canvasElement, handler.maxAltitudeM);
			return scene.destroy;
		} catch (error) {
			console.error(error);
			unsupported = true;
		}
	});

	$effect(() => scene?.setPose(handler.altitudeM, handler.attitude));
	$effect(() => scene?.setAxesVisible(handler.axesVisible));
</script>

<div class="rocket-viewer position-relative flex-main-container">
	<canvas
		class="rocket-viewer-canvas position-absolute"
		class:display-none={unsupported}
		bind:this={canvasElement}
	></canvas>

	{#if unsupported}
		<p class="padd-md">{handler.unsupportedText}</p>
	{:else}
		<div
			class="rocket-viewer-overlay position-absolute display-flex-column align-items-flex-end gap-sm"
		>
			<output class="rocket-viewer-readout font-body-3 tabular-nums padd-x-sm padd-y-xs">
				{handler.readoutLabel}
				<b class="rocket-viewer-readout-value">{handler.readoutValue}</b>
			</output>

			{#if handler.parachute}
				<ParachuteIcon handler={handler.parachute} />
			{/if}
		</div>
	{/if}
</div>
