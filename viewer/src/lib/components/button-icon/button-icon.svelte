<script lang="ts" module>
	export type HandlerButtonIcon = {
		icon: string;
		/** What the button does, shown on hover and read out by assistive technology */
		title: string;
		disabled?: boolean;
		onClick: () => void;
	};
</script>

<script lang="ts">
	import './button-icon.scss';

	let { handler }: { handler: HandlerButtonIcon } = $props();
</script>

<button
	type="button"
	class="button-icon no-flex-shrink"
	title={handler.title}
	disabled={handler.disabled}
	aria-disabled={handler.disabled ?? false}
	aria-label={handler.title}
	onclick={handler.onClick}
>
	<span class="button-icon-icon material-symbols-outlined">{handler.icon}</span>
</button>
