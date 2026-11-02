import { svelte } from '@sveltejs/vite-plugin-svelte';
import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vite';

export default defineConfig({
	plugins: [svelte()],
	resolve: {
		alias: { $lib: fileURLToPath(new URL('./src/lib', import.meta.url)) }
	},
	// Three.js alone is over the default limit. It is one page, so splitting it would gain nothing
	build: { chunkSizeWarningLimit: 1000 },
	// The decoder lives in ../tools
	server: { fs: { allow: ['..'] } }
});
