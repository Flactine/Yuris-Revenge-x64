// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, rmdirSync, unlinkSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

const comparator = fileURLToPath(new URL('./compare_frame_traces.mjs', import.meta.url));
// Original F1 format, emitted by the frame writer check before the F2 change.
const frame1 = [
    'F1 123 89abcdef 1122334455667788 2',
    'O 0 7 8 2 -10 20 30 100 00000005',
    'O 1 9 4 -1 0 1 -5 0 00000002',
    'E 36cfd2d8745afbb4',
    '',
].join('\n');

function frame2(frame) {
    return [
        `F2 ${frame} 89abcdef 1122334455667788 2 2 00000000 4294967295`,
        'O 0 7 8 2 -10 20 30 100 00000005',
        'O 1 9 4 -1 0 1 -5 0 00000002',
        'H 0 3 1050 150 -1 2 00000001',
        'H 1 4 1000 600 0 3 00000000',
        'E 60ac183527b74db1',
        '',
    ].join('\n');
}

function run(left, right, ...args) {
    const dir = mkdtempSync(join(tmpdir(), 'yr-trace-check-'));
    const expected = join(dir, '预期.trace');
    const actual = join(dir, '实际.trace');
    writeFileSync(expected, left);
    if (right !== undefined) writeFileSync(actual, right);
    try {
        const result = spawnSync(process.execPath, [comparator, ...args, expected, actual], { encoding: 'utf8' });
        assert.ifError(result.error);
        assert.equal(result.signal, null);
        return { status: result.status, output: (result.stdout + result.stderr).trim() };
    } finally {
        if (right !== undefined) unlinkSync(actual);
        unlinkSync(expected);
        rmdirSync(dir);
    }
}

test('matches F1 and F2 trace records independently of line endings', () => {
    assert.deepEqual(run(frame1, frame1), { status: 0, output: 'MATCH: 1 frame record' });
    const trace = frame2(123) + frame2(124);
    assert.deepEqual(run(trace, trace.replaceAll('\n', '\r\n')), { status: 0, output: 'MATCH: 2 frame records' });
    assert.deepEqual(run(frame1, frame2(123)), { status: 1, output: 'DIFFER: frame 123 schema: expected F1, actual F2' });
});

test('reports the first changed object state before later fields, digests or frames', () => {
    const prefix = frame2(123);
    const expected = prefix + frame2(124) + frame2(125);
    const actual = prefix + frame2(124).replace('-10 20 30 100', '-9 20 30 99')
        .replace('60ac183527b74db1', '10ac183527b74db1') + frame2(126);
    assert.deepEqual(run(expected, actual), {
        status: 1, output: 'DIFFER: frame 124 object[0] (expected ID 7) x: expected -10, actual -9',
    });
    assert.deepEqual(run(frame1, frame1.replace('0 1 -5 0', '0 1 -5 1')), {
        status: 1, output: 'DIFFER: frame 123 object[1] (expected ID 9) health: expected 0, actual 1',
    });
});

test('reports the first changed house, start seed or digest', () => {
    const frame = frame2(123);
    assert.deepEqual(run(frame, frame.replace('1000 600 0', '1000 600 12')), {
        status: 1, output: 'DIFFER: frame 123 house[1] (expected ID 4) build_structure: expected 0, actual 12',
    });
    assert.deepEqual(run(frame, frame.replace('4294967295', '12345')), {
        status: 1, output: 'DIFFER: frame 123 seed: expected 4294967295, actual 12345',
    });
    assert.deepEqual(run(frame, frame.replace('60ac183527b74db1', '10ac183527b74db1')), {
        status: 1, output: 'DIFFER: frame 123 digest: expected 60ac183527b74db1, actual 10ac183527b74db1',
    });
});

test('only accepts compact F2/E records with the explicit summary flag', () => {
    const summary = frame2(123).replace(/^[OH] .*\n/gm, '');
    assert.deepEqual(run(summary, summary, '--summary'), { status: 0, output: 'MATCH: 1 frame record' });
    assert.equal(run(summary, summary).status, 2);
    assert.equal(run(frame1, frame1, '--summary').status, 2);
    assert.equal(run(summary, frame2(123), '--summary').status, 2);
    assert.equal(run(summary, summary.slice(0, -2), '--summary').status, 2);
    assert.deepEqual(run(summary, summary.replace('60ac183527b74db1', '10ac183527b74db1'), '--summary'), {
        status: 1, output: 'DIFFER: frame 123 digest: expected 60ac183527b74db1, actual 10ac183527b74db1',
    });
});

test('checks a requested number of complete frames', () => {
    assert.deepEqual(run(frame2(123) + frame2(124), frame2(123) + 'F2 partial', '--frames', '1'), {
        status: 0, output: 'MATCH: first 1 frame record',
    });
    assert.deepEqual(run(frame2(123) + frame2(124), frame2(123)), {
        status: 1, output: 'DIFFER: actual trace ended before frame 124',
    });
    assert.deepEqual(run(frame2(123), frame2(123), '--frames', '2'), {
        status: 1, output: 'DIFFER: both traces ended after 1 frame (requested 2)',
    });
});

test('rejects unreadable, empty, malformed and truncated inputs', () => {
    for (const [left, right, message] of [
        [frame1, undefined, /ENOENT/],
        ['', '', /both traces are empty/],
        [frame1, frame1.replace('100 00000005', '100 00000005 0000000100000000'), /expected frame 123 object 0/],
        [frame1, frame1.replace('O 1', 'O 0'), /expected frame 123 object 1/],
        [frame1, frame1.replace(/E .*\n/, ''), /expected frame 123 footer/],
        [frame1, frame1.slice(0, -3), /incomplete trace record/],
        [frame2(123), frame2(123).replace(/H 1 .*\n/, ''), /expected frame 123 house 1/],
    ]) {
        const result = run(left, right);
        assert.equal(result.status, 2);
        assert.match(result.output, message);
    }
});

test('move requests distinguish frame, actor and destination without comparing unrelated effects', () => {
    const first = 'move-request 75 1040422 63 70\n';
    const later = 'move-request 216 1040422 61 67\n';
    assert.equal(run('aim 45 7 8 5 27\n' + first, first.replace('\n', '\r\n'), '--moves').status, 0);
    assert.equal(run('aim 45 7 8 5 27\n', '', '--moves').status, 0);
    for (const change of [later, first.replace('422', '420'), first.replace('70', '71'), '', first + later]) {
        const result = run(first, change, '--moves');
        assert.equal(result.status, 1);
        assert.match(result.output, /DIFFER: move request/);
    }
    assert.equal(run(first, 'move-request 75\n', '--moves').status, 2);
    assert.equal(run(first, first, '--moves', '--frames', '1').status, 2);
});
