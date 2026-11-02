<script lang="ts" module>
	export type HandlerButtonIcon = {
		icon: string;
		/** What the button does, shown on hover and read out by assistive technology */
		title: string;
		/** Set on a button that stays on or off, to whether it is on */
		pressed?: boolean;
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
	class:button-icon-pressed={handler.pressed}
	title={handler.title}
	disabled={handler.disabled}
	aria-disabled={handler.disabled ?? false}
	aria-label={handler.title}
	aria-pressed={handler.pressed}
	onclick={handler.onClick}
>
	<span class="button-icon-icon material-symbols-outlined">{handler.icon}</span>
</button>
