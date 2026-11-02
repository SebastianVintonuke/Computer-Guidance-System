<script lang="ts" module>
	export type StepperStepStatus = 'done' | 'current' | 'pending';

	export type StepperStep = {
		title: string;
		detail: string;
		status: StepperStepStatus;
		/** A step that cannot be selected */
		disabled: boolean;
	};

	export type HandlerStepper = {
		steps: Array<StepperStep>;
		onSelectStep: (index: number) => void;
	};
</script>

<script lang="ts">
	import './stepper.scss';

	let { handler }: { handler: HandlerStepper } = $props();
</script>

<ol class="stepper">
	{#each handler.steps as step, index (step.title)}
		<li class="stepper-item stepper-item-{step.status} position-relative">
			<button
				type="button"
				class="stepper-button display-flex align-items-flex-start gap-sm padd-x-sm padd-y-xs"
				disabled={step.disabled}
				aria-current={step.status === 'current' ? 'step' : undefined}
				onclick={() => handler.onSelectStep(index)}
			>
				<span
					class="stepper-marker font-caption position-relative no-flex-shrink display-flex align-items-center justify-content-center"
					aria-hidden="true"
				>
					{#if step.status === 'done'}
						<span class="stepper-marker-icon material-symbols-outlined">check</span>
					{:else}
						{index + 1}
					{/if}
				</span>

				<span class="display-flex-column flex-main-container">
					<span class="stepper-title font-body-2">{step.title}</span>
					<span class="stepper-detail font-caption overflow-wrap-break-word">{step.detail}</span>
				</span>
			</button>
		</li>
	{/each}
</ol>
