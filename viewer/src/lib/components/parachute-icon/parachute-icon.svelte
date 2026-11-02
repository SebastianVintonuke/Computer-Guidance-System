<script lang="ts" module>
	export type HandlerParachuteIcon = {
		/** Drawn inside the circle that hangs from the canopy */
		label: string;
		/** What the icon stands for, shown on hover and read out by assistive technology */
		title: string;
	};
</script>

<script lang="ts">
	import './parachute-icon.scss';

	let { handler }: { handler: HandlerParachuteIcon } = $props();
</script>

<svg
	class="parachute-icon no-flex-shrink"
	viewBox="0 0 48 64"
	role="img"
	aria-label={handler.title}
>
	<title>{handler.title}</title>

	<g class="parachute-icon-lines">
		<path d="M4 24 A20 20 0 0 1 44 24" />
		<path d="M4 24 Q9 18 14 24 Q19 18 24 24 Q29 18 34 24 Q39 18 44 24" />
		<path d="M24 4 Q12 10 14 24 M24 4 V24 M24 4 Q36 10 34 24" />
		<path d="M4 24 L24 39 M14 24 L24 39 M34 24 L24 39 M44 24 L24 39" />
		<circle cx="24" cy="50" r="11" />
	</g>

	<text class="parachute-icon-label" x="24" y="50">{handler.label}</text>
</svg>
