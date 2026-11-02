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

	let { handler }: { handler: HandlerStartPage } = $props();
</script>

<main
	class="start-page background-graph-paper display-flex-column flex-main-container align-items-center justify-content-center gap-md padd-md text-align-center"
>
	<h1 class="font-display-2">CGS Visor</h1>

	<p class="font-body-3">Cargar/Soltar Log (.BIN)</p>

	<FilePicker
		handler={{
			label: 'Abrir Log',
			icon: 'folder_open',
			accept: handler.fileAccept,
			onFileChosen: handler.onFileChosen
		}}
	/>

	{#if handler.fileError}
		<Notice handler={{ kind: 'error', text: handler.fileError }} />
	{/if}
</main>
