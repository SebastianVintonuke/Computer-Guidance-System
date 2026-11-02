export const colors = {
	// Grayscale
	'grayscale-white': '#ffffff',
	'grayscale-50': '#fafafa',
	'grayscale-100': '#e6e6e6',
	'grayscale-500': '#808080',
	'grayscale-600': '#525252',
	'grayscale-900': '#222222',
	'grayscale-950': '#111111',

	// Institutional palette
	'fiuba-institutional-palette-1': '#1d2554',
	'fiuba-institutional-palette-2': '#91bde1',
	'fiuba-institutional-palette-3': '#bdd7ed',
	'fiuba-institutional-palette-4': '#f7a600',
	'fiuba-institutional-palette-5': '#fccd8e',
	'fiuba-institutional-palette-6': '#ffffff',

	// Custom palette
	'fiuba-custom-palette-1': '#6861ac',
	'fiuba-custom-palette-2': '#952b6c',
	'fiuba-custom-palette-3': '#6861ac',
	'fiuba-custom-palette-4': '#00b8db',
	'fiuba-custom-palette-5': '#3bc3ad',
	'fiuba-custom-palette-6': '#6bbf3a',
	'fiuba-custom-palette-7': '#ef4230',
	'fiuba-custom-palette-8': '#ff7621',

	// Rocket livery
	'rocket-livery-blue': '#2b2a8a',
	'rocket-livery-yellow': '#ffd12a'
} as const;

export type ColorName = keyof typeof colors;
