/* eslint-disable simple-import-sort/imports */

// The shared styles go first, so that the ones of each component can build on them. Stylesheets apply
// in the order they are imported, which is why the sorting of the imports is off here
import '$lib/styles/normalize.css';
import '$lib/styles/index.scss';
import '@fontsource/roboto/400.css';
import '@fontsource/roboto/500.css';
import '@fontsource/roboto/600.css';
import '@fontsource/roboto/700.css';
import 'material-symbols/outlined.css';

import { mount } from 'svelte';

import App from './app.svelte';

const target = document.getElementById('app');
if (!target) throw new Error('the page has no #app element');

mount(App, { target });
