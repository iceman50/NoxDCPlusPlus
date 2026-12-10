// Copyright (C) 2026 iceman50
// Choosing how the page looks. Every account may: nothing of this is sent to the server (see look.js).

import { h } from './dom.js';

const look = window.dcppLook;

// A few made-up lines, since the styles differ most in how a chat looks.
function sample() {
	const line = (classes, who, text) => h('div', { class: `message${classes}` },
		h('time', {}, '12:34'), h('span', { class: 'nick' }, who), h('span', { class: 'text' }, text));

	return h('div', { class: 'card messages sample', 'aria-hidden': 'true' },
		line('', 'someone', 'This is how a message looks.'),
		line(' op', 'operator', 'One from a hub operator.'),
		line(' self', 'you', 'And one of your own.'),
		line(' mention', 'someone', 'One that names you stands out.'));
}

function group(name, legend, extra) {
	return h('fieldset', { class: `choices ${name}` },
		h('legend', {}, legend),
		look.choices[name].map(([value, text, hint]) => h('label', { class: 'check' },
			h('input', { type: 'radio', name: `look-${name}`, value, checked: look.get(name) === value,
				onchange: () => look.set(name, value) }),
			extra?.(value),
			h('span', {}, text, hint ? h('span', { class: 'detail' }, ` ${hint}`) : null))));
}

export function appearanceView(container) {
	container.append(h('div', { class: 'page' },
		h('div', { class: 'row toolbar' }, h('h2', {}, 'Appearance')),
		h('div', { class: 'form' },
			sample(),
			group('style', 'Style'),
			group('colors', 'Colors', value => h('span', { class: `swatch ${value}`, 'aria-hidden': 'true' })),
			group('mode', 'Light or dark'),
			h('p', { class: 'detail' }, 'This is kept in this browser, so a phone and a computer can each look their own way.'))));
}
