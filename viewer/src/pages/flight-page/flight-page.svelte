<script lang="ts" module>
	import type { FlightPlayer } from '$lib/utils/flight/flightPlayer.svelte';
	import type { Flight } from '$lib/utils/flight/flightReconstruction';

	export type HandlerFlightPage = {
		flight: Flight;
		fileName: string;
		player: FlightPlayer;
		/** Why the last file could not be opened, if it could not */
		fileError: string;
		fileAccept: string;
		onFileChosen: (file: File) => void;
	};
</script>

<script lang="ts">
	import ButtonIcon from '$lib/components/button-icon/button-icon.svelte';
	import FilePicker from '$lib/components/file-picker/file-picker.svelte';
	import Notice from '$lib/components/notice/notice.svelte';
	import PlaybackBar from '$lib/components/playback-bar/playback-bar.svelte';
	import ReadingCard from '$lib/components/reading-card/reading-card.svelte';
	import RocketViewer from '$lib/components/rocket-viewer/rocket-viewer.svelte';
	import Stepper from '$lib/components/stepper/stepper.svelte';
	import { altitudeAt } from '$lib/utils/flight/flightAltitude';
	import { attitudeAt } from '$lib/utils/flight/flightAttitude';

	import {
		viewActiveParachute,
		viewAltitude,
		viewAxesToggle,
		viewClock,
		viewFlightOrigin,
		viewLogDamage,
		viewLogVersion,
		viewPlaybackToggle,
		viewSensorCards,
		viewStageSteps,
		viewTimeline
	} from './flight-page.render';

	import './flight-page.scss';

	let { handler }: { handler: HandlerFlightPage } = $props();

	let axesVisible = $state(false);

	const currentUs = $derived(handler.player.currentUs);
	const altitudeM = $derived(altitudeAt(handler.flight.altitudePoints, currentUs));
	const origin = $derived(viewFlightOrigin(handler.flight));
	const logDamage = $derived(viewLogDamage(handler.flight));
	const logVersion = $derived(viewLogVersion(handler.flight));

	function onSelectStage(index: number) {
		const enteredUs = handler.flight.stages[index]?.enteredUs;

		if (enteredUs !== undefined) handler.player.seek(enteredUs);
	}
</script>

<div class="flight-page display-flex-column flex-main-container">
	<div class="flight-page-body display-flex flex-main-container">
		<aside class="flight-page-panel display-flex-column gap-lg padd-md overflow-y-auto">
			<header class="display-flex-column align-items-flex-start gap-sm">
				<div class="flight-page-heading display-flex align-items-flex-start gap-sm">
					<div class="flight-page-heading-text display-flex-column align-items-flex-start gap-sm">
						<h1 class="flight-page-file-name font-title-2 text-ellipsis" title={handler.fileName}>
							{handler.fileName}
						</h1>

						<p class="flight-page-origin font-caption display-flex align-items-center gap-xs">
							{#if origin.badge}
								<span class="flight-page-badge padd-x-xs">{origin.badge}</span>
							{/if}
							{origin.details}
						</p>
					</div>

					<div class="no-flex-shrink">
						<FilePicker
							handler={{
								label: 'Abrir Log',
								icon: 'folder_open',
								accept: handler.fileAccept,
								onFileChosen: handler.onFileChosen
							}}
						/>
					</div>
				</div>

				{#if logVersion}
					<Notice handler={{ kind: 'warning', text: logVersion }} />
				{/if}

				{#if logDamage}
					<Notice handler={{ kind: 'warning', text: logDamage }} />
				{/if}

				{#if handler.fileError}
					<Notice handler={{ kind: 'error', text: handler.fileError }} />
				{/if}
			</header>

			<section class="display-flex-column gap-sm" aria-label="Etapas del vuelo">
				<h2 class="font-title-3">Etapas</h2>

				{#if handler.flight.stages.length === 0}
					<p class="flight-page-empty font-body-3">Este log no declara etapas.</p>
				{:else}
					<Stepper
						handler={{
							steps: viewStageSteps(handler.flight, currentUs),
							onSelectStep: onSelectStage
						}}
					/>
				{/if}
			</section>

			<section
				class="display-flex-column gap-md"
				aria-label="Datos de los sensores en este momento"
			>
				<h2 class="font-title-3">Sensores</h2>

				{#each viewSensorCards(handler.flight, currentUs) as card (card.id)}
					<ReadingCard handler={card} />
				{:else}
					<p class="flight-page-empty font-body-3">Este log no tiene sensores.</p>
				{/each}
			</section>
		</aside>

		<main class="flight-page-view display-flex flex-main-container">
			{#key handler.flight}
				<RocketViewer
					handler={{
						altitudeM,
						attitude: attitudeAt(handler.flight.attitudePoints, currentUs),
						maxAltitudeM: handler.flight.maxAltitudeM,
						axesVisible,
						readoutLabel: 'Altura',
						readoutValue: viewAltitude(altitudeM),
						parachute: viewActiveParachute(handler.flight, currentUs),
						unsupportedText: 'Este navegador no puede mostrar gráficos 3D.'
					}}
				/>
			{/key}
		</main>
	</div>

	<footer class="flight-page-footer align-items-center gap-md padd-x-md padd-y-sm">
		<ButtonIcon
			handler={{
				...viewAxesToggle(axesVisible),
				onClick: () => (axesVisible = !axesVisible)
			}}
		/>

		<PlaybackBar
			handler={{
				toggle: {
					...viewPlaybackToggle(handler.player.playing),
					onClick: () => handler.player.togglePlaying()
				},
				timeline: {
					...viewTimeline(handler.flight, currentUs),
					onSeek: (timeUs) => handler.player.seek(timeUs)
				},
				clock: viewClock(handler.flight, currentUs)
			}}
		/>
	</footer>
</div>
