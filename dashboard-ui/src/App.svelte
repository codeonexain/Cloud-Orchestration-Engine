<script lang="ts">
import { onMount } from 'svelte';
import { connectWebSocket, onEvent } from './lib/websocket';
import type { BackendEvent } from './lib/websocket';

let events: BackendEvent[] = [];

onMount(() => {
	connectWebSocket();
	onEvent((ev) => {
		events = [ev, ...events].slice(0, 100); // Show latest 100 events
	});
});
</script>

<main>
	<h1>Backend Events</h1>
	<ul>
		{#each events as ev (ev.id)}
			<li>
				<pre>{JSON.stringify(ev, null, 2)}</pre>
			</li>
		{/each}
	</ul>
</main>
