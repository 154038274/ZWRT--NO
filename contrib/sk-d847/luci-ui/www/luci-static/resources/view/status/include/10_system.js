'use strict';
'require baseclass';
'require rpc';
'require fs';
'require tools.statuscache as statuscache';
'require uci';

const board = rpc.declare({ object: 'system', method: 'board' });
const info = rpc.declare({ object: 'system', method: 'info' });
const bench = rpc.declare({ object: 'luci', method: 'getCPUBench' });
const cpuInfo = rpc.declare({ object: 'luci', method: 'getCPUInfo' });
const version = rpc.declare({ object: 'luci', method: 'getVersion' });
const clock = rpc.declare({ object: 'luci', method: 'getUnixtime', expect: { result: 0 } });

function counters(raw) {
	const sample = new Map();
	for (const line of (raw || '').split('\n')) {
		const match = /^(cpu\d*)\s+(.+)$/.exec(line);
		if (!match)
			continue;
		const ticks = match[2].trim().split(/\s+/).slice(0, 8).map(Number);
		if (ticks.length < 4 || !ticks.every(v => Number.isSafeInteger(v) && v >= 0))
			continue;
		sample.set(match[1], {
			total: ticks.reduce((sum, value) => sum + value, 0),
			idle: ticks[3] + (ticks[4] || 0)
		});
	}
	return sample;
}

function usage(label, now, prev) {
	if (!now)
		return '暂不可用';
	if (!prev || now.total <= prev.total || now.idle < prev.idle)
		return '采样中…';
	const elapsed = now.total - prev.total;
	const pct = Math.max(0, 100 * (1 - (now.idle - prev.idle) / elapsed)).toFixed(1);
	return E('div', { style: 'display:flex;align-items:center;gap:.8em' }, [
		E('strong', { style: 'min-width:5.5ch;font-variant-numeric:tabular-nums' }, pct + '%'),
		E('div', {
			role: 'progressbar', 'aria-label': label, 'aria-valuemin': 0,
			'aria-valuemax': 100, 'aria-valuenow': pct,
			style: 'flex:1;height:6px;border-radius:3px;overflow:hidden;background:rgba(128,128,128,.22)'
		}, E('div', { style: 'height:100%;background:var(--primary,#3796ad);width:' + pct + '%' }))
	]);
}

function localTime(seconds) {
	if (!seconds)
		return null;
	const zone = uci.get('system', '@system[0]', 'zonename')?.replaceAll(' ', '_') || 'UTC';
	return new Intl.DateTimeFormat(undefined, {
		dateStyle: 'medium',
		timeStyle: Number(uci.get('system', '@system[0]', 'clock_timestyle') || 0) ? 'full' : 'long',
		hourCycle: Number(uci.get('system', '@system[0]', 'clock_hourcycle') || 0) ? 'h12' : undefined,
		timeZone: zone
	}).format(new Date(seconds * 1000));
}

return baseclass.extend({
	title: _('System'),
	load: function() {
		return Promise.all([
			L.resolveDefault(statuscache.get('system.board', board, 30000), {}),
			L.resolveDefault(statuscache.get('system.info', info), {}),
			L.resolveDefault(statuscache.get('luci.bench', bench, 30000), {}),
			L.resolveDefault(cpuInfo(), {}),
			L.resolveDefault(fs.read('/proc/stat'), null),
			L.resolveDefault(statuscache.get('luci.version', version, 30000), { branch: 'LuCI' }),
			L.resolveDefault(clock(), 0),
			L.resolveDefault(fs.read('/proc/d847_flowstats'), null),
			uci.load('system')
		]);
	},
	render: function([device, system, test, cpu, raw, luci, seconds, flow]) {
		const release = device.release || {};
		const firmware = [release.description, release.revision && !release.description?.includes(release.revision)
			? release.revision : null].filter(Boolean).join(' ');
		const rows = [
			[_('Hostname'), device.hostname],
			[_('Model'), (device.model || '') + (test.cpubench || '')],
			[_('Architecture'), cpu.cpuinfo || device.system],
			[_('Target Platform'), release.target],
			[_('Firmware Version'), [firmware, luci.branch].filter(Boolean).join(' / ')],
			[_('Kernel Version'), device.kernel],
			[_('Local Time'), localTime(seconds)],
			[_('Uptime'), system.uptime != null ? '%t'.format(system.uptime) : null],
			[_('Load Average'), Array.isArray(system.load) ? system.load.map(v => (v / 65535).toFixed(2)).join(', ') : null]
		];
		const current = counters(raw);
		for (const [id, label] of [['cpu', 'CPU 总占用率'], ['cpu0', '核心 0（CPU0）占用率'], ['cpu1', '核心 1（CPU1）占用率']])
			rows.push([label, usage(label, current.get(id), this.previous?.get(id))]);
		this.previous = current;
		const counts = /^(\d+)\s+(\d+)$/.exec((flow || '').trim());
		rows.push(['转发流数', counts
			? E('span', { title: '按卸载连接统计，双向只计一次，未卸载的普通连接不计入' },
				'硬件 ' + counts[1] + ' / 软件 ' + counts[2])
			: '暂不可用']);
		return E('table', { 'class': 'table' }, rows.map(([label, value]) =>
			E('tr', { 'class': 'tr' }, [
				E('td', { 'class': 'td left', width: '33%' }, [label]),
				E('td', { 'class': 'td left' }, [value ?? '?'])
			])));
	}
});
