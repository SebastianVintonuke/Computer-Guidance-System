<script lang="ts" module>
	export type HandlerStartPage = {
		/** Why the last file could not be opened, if it could not */
		fileError: string;
		fileAccept: string;
		onFileChosen: (file: File) => void;
	};
</script>

<script lang="ts">
	import FilePicker from '$lib/components/file-picker/file-picker.svelte';
	import Notice from '$lib/components/notice/notice.svelte';

	import './start-page.scss';

	let { handler }: { handler: HandlerStartPage } = $props();
</script>

<main
	class="start-page background-graph-paper display-flex-column flex-main-container align-items-center justify-content-center gap-md padd-md text-align-center"
>
	<h1 class="font-display-2">Visor de vuelos</h1>

	<p class="start-page-text font-body-1">
		Elegí un archivo de log (.BIN) o soltalo en esta página para reconstruir el vuelo.
	</p>

	<FilePicker
		handler={{
			label: 'Elegir un log',
			accept: handler.fileAccept,
			prominent: true,
			onFileChosen: handler.onFileChosen
		}}
	/>

	{#if handler.fileError}
		<Notice handler={{ kind: 'error', text: handler.fileError }} />
	{/if}
</main>
