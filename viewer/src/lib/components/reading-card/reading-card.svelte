<script lang="ts" module>
	export type Reading = {
		label: string;
		value: string;
	};

	export type HandlerReadingCard = {
		title: string;
		readings: Array<Reading>;
		/** A line about the readings as a whole, such as how old they are */
		note: string;
		/** The note warns about the readings, rather than just describing them */
		noteWarning?: boolean;
	};
</script>

<script lang="ts">
	import './reading-card.scss';

	let { handler }: { handler: HandlerReadingCard } = $props();
</script>

<div class="reading-card display-flex-column gap-xs">
	<h3 class="font-subtitle-2">{handler.title}</h3>

	{#if handler.readings.length > 0}
		<dl class="reading-card-readings font-body-3 tabular-nums">
			{#each handler.readings as reading (reading.label)}
				<dt class="reading-card-label">{reading.label}</dt>
				<dd class="text-align-end">{reading.value}</dd>
			{/each}
		</dl>
	{/if}

	<p class="reading-card-note font-caption" class:reading-card-note-warning={handler.noteWarning}>
		{handler.note}
	</p>
</div>
