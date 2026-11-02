<script lang="ts">
	import { FlightPlayer } from '$lib/utils/flight/flightPlayer.svelte';
	import { type Flight, reconstructFlight } from '$lib/utils/flight/flightReconstruction';

	import FlightPage from './pages/flight-page/flight-page.svelte';
	import StartPage from './pages/start-page/start-page.svelte';

	const FILE_ACCEPT = '.bin,.BIN';

	/** A log that was opened, and how far along its playback is */
	type FlightSession = {
		flight: Flight;
		fileName: string;
		player: FlightPlayer;
	};

	let session = $state.raw<FlightSession>();
	let fileError = $state('');

	/** Opens a log. If it cannot be read, the flight that is open stays open */
	async function openFile(file: File): Promise<void> {
		try {
			const flight = reconstructFlight(new Uint8Array(await file.arrayBuffer()));

			session?.player.pause();
			session = {
				flight,
				fileName: file.name,
				player: new FlightPlayer(flight.startUs, flight.endUs)
			};
			fileError = '';
		} catch (cause) {
			const reason = cause instanceof Error ? cause.message : String(cause);
			fileError = `No se pudo leer ${file.name}: ${reason}`;
		}
	}

	function onFileChosen(file: File) {
		void openFile(file);
	}

	function onWindowDrop(event: DragEvent) {
		event.preventDefault();

		const file = event.dataTransfer?.files[0];
		if (file) void openFile(file);
	}
</script>

<svelte:window ondragover={(event) => event.preventDefault()} ondrop={onWindowDrop} />

{#if session}
	<FlightPage
		handler={{
			flight: session.flight,
			fileName: session.fileName,
			player: session.player,
			fileError,
			fileAccept: FILE_ACCEPT,
			onFileChosen
		}}
	/>
{:else}
	<StartPage handler={{ fileError, fileAccept: FILE_ACCEPT, onFileChosen }} />
{/if}
