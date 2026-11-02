# Viewer Rules

Conventions of the flight viewer, adapted from those of `Algorithm-Design-By-Example`. What the viewer
does, and how a flight is rebuilt, is in [README.md](README.md).

## Stack and Commands

**Vite + Svelte 5 + TypeScript + Three.js**, with `npm`. Every command runs from `viewer/`.

- `npm run dev` — development server.
- `npm run check` — static type checking (`svelte-check`).
- `npm run lint` — Prettier and ESLint.
- `npm run format` — ESLint fixes and Prettier.
- `npm test` — tests, run by Node.

> **Mandatory:** run `npm run format && npm run check && npm run lint && npm test` after any
> modification.

## Architecture

```
src/
├── main.ts
├── app.svelte
├── pages/
└── lib/
    ├── styles/
    ├── components/
    └── utils/
```

- `app.svelte` — opens the files and picks the page. Nothing else.
- `pages/` — one directory per page, in kebab-case, holding its `.svelte`, its `.scss` and its
  `.render.ts`. Orchestration only: a page connects the logic to the components.
- `lib/styles/` — shared design primitives (colors, spacing, typography, layout). Nothing is hardcoded
  locally that belongs here.
- `lib/components/` — components generic enough to be reused, which know nothing about flights. One
  directory per component, in kebab-case, holding its `.svelte` and its `.scss`.
- `lib/utils/` — the logic, grouped by topic in camelCase files. None of it depends on the page.

## Conventions

**Naming.** A code-level name is the PascalCase conversion of its file or directory name:
`button-icon.svelte` → `ButtonIcon`. Names say what a thing is, in full: `barometerSamples`, never
`baro`. Times carry their unit: `timeUs`. The decoder's `tUs` is read only where a record becomes a
`SensorSample`.

**Single prop.** No component receives more than one property: `handler`, an object grouping all data
and functions, of a type named `Handler[ComponentName]` and exported from the `<script module>`. It
does not use `$bindable`: a child reports what happened through an `onX` function, and whoever owns
the state updates it.

```svelte
<script lang="ts" module>
	export type HandlerButtonIcon = { icon: string; onClick: () => void };
</script>

<script lang="ts">
	let { handler }: { handler: HandlerButtonIcon } = $props();
</script>
```

Read `handler.icon` where it is used. **Never destructure `handler`**, which would freeze the values
it held at that moment.

**Logic and representation.** Three layers, each one unaware of the next:

- `lib/utils/` computes. Anything needing runes is a class in a `.svelte.ts` file, like
  `FlightPlayer`, which is the only owner of the current moment and of the animation frames.
- `<page>.render.ts` decides what is shown: pure `viewX` functions returning data shaped as the
  handlers, and every text and name table of the page. Functions stay out of it: what a control does
  is wired by the page.
- Components draw what they are handed.

**Style separation.** Local `<style>` blocks are prohibited. A component's classes live in its own
`.scss` file, imported as a side effect from its `<script>`. Anything shared goes to `lib/styles/`.
Colors are variables of `colors.scss`, or `ColorName`s of `colors.ts` for the 3D scene, never hex.

**CSS class naming.** Classes are based on the component's full kebab-case name, never an
abbreviation; sub-parts are hyphenated suffixes: `.stepper`, `.stepper-marker`.

**Flexbox-first layout.** Use `display-flex` for horizontal containers and `display-flex-column` for
vertical ones. Anything that must take up the available room gets `flex-main-container`, never a
hardcoded size.

**Comments.** In English, while the interface is in Spanish. `/** ... */` without `@param` or
`@returns`, saying what the signature cannot.

**Types.** `type` rather than `interface`, and `Array<T>` rather than `T[]`.

## Imports in Tests

`npm test` runs the TypeScript directly on Node, which does not know the `$lib` alias. Everything the
tests reach (`lib/utils/`, except `.svelte.ts` files, and `<page>.render.ts`) imports values through
relative paths ending in `.ts`. Its `import type`s may use `$lib`, since they are erased. Components
and pages always use `$lib`.
