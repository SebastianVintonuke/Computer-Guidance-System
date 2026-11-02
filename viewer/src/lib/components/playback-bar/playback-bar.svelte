<script lang="ts" module>
	import type { HandlerButtonIcon } from '$lib/components/button-icon/button-icon.svelte';
	import type { HandlerTimeline } from '$lib/components/timeline/timeline.svelte';

	export type HandlerPlaybackBar = {
		/** The button that plays and pauses */
		toggle: HandlerButtonIcon;
		timeline: HandlerTimeline;
		/** Where the playback is, as text */
		clock: string;
	};
</script>

<script lang="ts">
	import ButtonIcon from '$lib/components/button-icon/button-icon.svelte';
	import Timeline from '$lib/components/timeline/timeline.svelte';

	import './playback-bar.scss';

	let { handler }: { handler: HandlerPlaybackBar } = $props();
</script>

<div class="playback-bar display-flex align-items-center gap-md">
	<ButtonIcon handler={handler.toggle} />
	<Timeline handler={handler.timeline} />
	<output class="playback-bar-clock font-body-3 tabular-nums no-flex-shrink">{handler.clock}</output
	>
</div>
