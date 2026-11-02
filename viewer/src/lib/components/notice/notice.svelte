<script lang="ts" module>
	export type NoticeKind = 'warning' | 'error';

	export type HandlerNotice = {
		kind: NoticeKind;
		text: string;
	};
</script>

<script lang="ts">
	import './notice.scss';

	let { handler }: { handler: HandlerNotice } = $props();
</script>

<p
	class="notice notice-{handler.kind} font-body-3 overflow-wrap-break-word padd-x-sm padd-y-xs"
	role={handler.kind === 'error' ? 'alert' : undefined}
>
	{handler.text}
</p>
