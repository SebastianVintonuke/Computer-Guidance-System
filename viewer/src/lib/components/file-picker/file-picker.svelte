<script lang="ts" module>
	export type HandlerFilePicker = {
		label: string;
		/** File types offered by the browser's dialog, as the `accept` attribute of an input */
		accept: string;
		/** The main action of its page, rather than one control among others */
		prominent?: boolean;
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
	class="file-picker font-body-3 padd-x-md padd-y-sm cursor-pointer"
	class:file-picker-prominent={handler.prominent}
>
	{handler.label}
	<input type="file" class="visually-hidden" accept={handler.accept} onchange={onInputChange} />
</label>
