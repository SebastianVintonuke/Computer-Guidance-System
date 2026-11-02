<script lang="ts" module>
	export type HandlerFilePicker = {
		label: string;
		/** Drawn instead of the label, which is then shown on hover and read out by assistive technology */
		icon?: string;
		/** File types offered by the browser's dialog, as the `accept` attribute of an input */
		accept: string;
		onFileChosen: (file: File) => void;
	};
</script>

<script lang="ts">
	import './file-picker.scss';

	let { handler }: { handler: HandlerFilePicker } = $props();

	function onInputChange(event: Event & { currentTarget: HTMLInputElement }) {
		const input = event.currentTarget;
		const file = input.files?.[0];

		if (file) handler.onFileChosen(file);

		// Allows choosing the same file again
		input.value = '';
	}
</script>

<label
	class="file-picker font-body-3 cursor-pointer"
	class:padd-x-md={!handler.icon}
	class:padd-y-sm={!handler.icon}
	class:file-picker-with-icon={handler.icon}
	title={handler.icon ? handler.label : undefined}
>
	{#if handler.icon}
		<span class="file-picker-icon material-symbols-outlined" aria-hidden="true">{handler.icon}</span
		>
	{:else}
		{handler.label}
	{/if}
	<input
		type="file"
		class="visually-hidden"
		accept={handler.accept}
		aria-label={handler.icon ? handler.label : undefined}
		onchange={onInputChange}
	/>
</label>
