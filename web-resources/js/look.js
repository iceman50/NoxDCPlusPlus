// Copyright (C) 2026 iceman50
// How the page looks: the style, the colors, and light or dark. Kept in this browser, whoever signs in.
// A plain script in the head rather than a module, so that the first thing painted already looks right.

'use strict';

window.dcppLook = (() => {
	const KEY = 'dcpp.look';

	// The first of each is the default. The names are the data-* attributes the style sheets go by.
	const choices = {
		style: [
			['standard', 'Standard', 'Roomy and plain'],
			['classic', 'Classic', 'Like the desktop program: compact, tabs along the top'],
			['terminal', 'Terminal', 'Monospace, with nicks in a column of their own'],
			['soft', 'Soft', 'Like a phone app, with chat bubbles']
		],
		colors: [
			['own', 'The style\'s own'],
			['ocean', 'Ocean'],
			['forest', 'Forest'],
			['amber', 'Amber'],
			['rose', 'Rose'],
			['violet', 'Violet'],
			['graphite', 'Graphite'],
			['contrast', 'High contrast']
		],
		mode: [
			['auto', 'Same as this device'],
			['light', 'Light'],
			['dark', 'Dark']
		]
	};

	const root = document.documentElement;
	const deviceDark = window.matchMedia('(prefers-color-scheme: dark)');

	const read = () => {
		let kept = null;
		try {
			kept = JSON.parse(localStorage.getItem(KEY));
		} catch {
			// Nothing usable was kept.
		}

		const chosen = {};
		for(const [name, list] of Object.entries(choices)) {
			chosen[name] = list.some(([value]) => value === kept?.[name]) ? kept[name] : list[0][0];
		}
		return chosen;
	};

	let chosen = read();

	const apply = () => {
		root.dataset.style = chosen.style;
		root.dataset.colors = chosen.colors;
		root.dataset.mode = chosen.mode === 'auto' ? (deviceDark.matches ? 'dark' : 'light') : chosen.mode;

		// The color of the bar a phone puts around the page.
		let meta = document.querySelector('meta[name="theme-color"]');
		if(!meta) {
			meta = document.createElement('meta');
			meta.name = 'theme-color';
			document.head.append(meta);
		}
		const style = getComputedStyle(root);
		meta.content = (style.getPropertyValue('--page') || style.getPropertyValue('--bg')).trim();
	};

	apply();
	deviceDark.addEventListener('change', apply);
	// Another tab changed it.
	window.addEventListener('storage', e => {
		if(e.key === KEY) {
			chosen = read();
			apply();
		}
	});

	return {
		choices,
		get: name => chosen[name],
		set(name, value) {
			chosen[name] = value;
			try {
				localStorage.setItem(KEY, JSON.stringify(chosen));
			} catch {
				// It then holds until the page is left.
			}
			apply();
		}
	};
})();
