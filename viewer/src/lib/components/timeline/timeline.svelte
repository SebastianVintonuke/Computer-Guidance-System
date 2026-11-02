<script lang="ts" module>
	export type TimelineMark = {
		/** Where it falls along the range: 0 at `min`, 1 at `max` */
		position: number;
		/** What happens there, shown on hover */
		title: string;
	};

	export type HandlerTimeline = {
		min: number;
		max: number;
		step: number;
		value: number;
		/** What the slider moves through, read out by assistive technology */
		label: string;
		/** The value as words, read out by assistive technology */
		valueText: string;
		marks: Array<TimelineMark>;
		onSeek: (value: number) => void;
	};
</script>

<script lang="ts">
	import './timeline.scss';

	let { handler }: { handler: HandlerTimeline } = $props();
</script>

<div class="timeline position-relative flex-main-container">
	<input
		type="range"
		class="timeline-input position-absolute cursor-pointer"
		min={handler.min}
		max={handler.max}
		step={handler.step}
		value={handler.value}
		aria-label={handler.label}
		aria-valuetext={handler.valueText}
		oninput={(event) => handler.onSeek(Number(event.currentTarget.value))}
	/>

	{#each handler.marks as mark (mark.title)}
		<span
			class="timeline-mark position-absolute pointer-events-none"
			style="--timeline-mark-position: {mark.position}"
			title={mark.title}
		></span>
	{/each}
</div>
