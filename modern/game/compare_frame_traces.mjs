// SPDX-License-Identifier: GPL-3.0-or-later
import { createReadStream } from 'node:fs';
import { parseArgs } from 'node:util';

const frameFields = ['schema', 'frame', 'scenario_crc', 'rng_state', 'object_count', 'house_count', 'outcome_flags', 'seed'];
const objectFields = ['record', 'index', 'id', 'type', 'owner', 'x', 'y', 'z', 'health', 'flags'];
const houseFields = ['record', 'index', 'id', 'credits', 'harvested_credits', 'build_structure', 'building_count', 'flags'];
const integer = '-?[0-9]{1,10}';
const count = '[0-9]{1,10}';
const hex32 = '[0-9a-f]{8}';
const hex64 = '[0-9a-f]{16}';
const linePattern = (...fields) => new RegExp(`^${fields.join(' ')}$`);
const frame1 = linePattern('F1', integer, hex32, hex64, count);
const frame2 = linePattern('F2', integer, hex32, hex64, count, count, hex32, count);
const object = linePattern('O', count, integer, integer, integer, integer, integer, integer, integer, hex32);
const house = linePattern('H', count, integer, integer, integer, integer, integer, hex32);
const footer = linePattern('E', hex64);

// Keep only a read buffer and the current frame in memory. A writer record
// always ends with a newline, including the footer that completes a frame.
async function* readLines(path, maxTail = 128) {
    let tail = '';
    let lineNumber = 0;
    for await (const chunk of createReadStream(path, { encoding: 'utf8' })) {
        const lines = (tail + chunk).split('\n');
        tail = lines.pop();
        for (const line of lines) {
            ++lineNumber;
            yield line.endsWith('\r') ? line.slice(0, -1) : line;
        }
        if (tail.length > maxTail) throw new Error(`${path}:${lineNumber + 1}: trace record too long`);
    }
    if (tail) throw new Error(`${path}:${lineNumber + 1}: incomplete trace record`);
}

class TraceReader {
    constructor(path, summary) {
        this.summary = summary;
        this.path = path;
        this.lines = readLines(path);
        this.lineNumber = 0;
    }

    async nextLine() {
        const line = await this.lines.next();
        if (line.done) return undefined;
        ++this.lineNumber;
        return line.value;
    }

    async readRows(pattern, description, size) {
        const rows = [];
        for (let index = 0; index < size; ++index) {
            const line = await this.nextLine();
            if (line === undefined || !pattern.test(line) || Number(line.split(' ', 2)[1]) !== index) {
                const lineNumber = this.lineNumber + (line === undefined ? 1 : 0);
                throw new Error(`${this.path}:${lineNumber}: expected ${description} ${index}`);
            }
            rows.push(line);
        }
        return rows;
    }

    async readFrame() {
        const line = await this.nextLine();
        if (line === undefined) return undefined;
        const version2 = frame2.test(line);
        if (!version2 && this.summary) throw new Error(`${this.path}:${this.lineNumber}: expected an F2 summary`);
        if (!version2 && !frame1.test(line)) {
            throw new Error(`${this.path}:${this.lineNumber}: expected an F1 or F2 frame header`);
        }
        const header = line.split(' ');
        const frame = `frame ${header[1]}`;
        const objectCount = Number(header[4]);
        const houseCount = version2 ? Number(header[5]) : 0;
        if (objectCount > 0xffffffff || houseCount > 0xffffffff) {
            throw new Error(`${this.path}:${this.lineNumber}: ${frame} record count out of range`);
        }
        if (version2 && Number(header[7]) > 0xffffffff) {
            throw new Error(`${this.path}:${this.lineNumber}: ${frame} seed out of range`);
        }
        const objects = this.summary ? [] : await this.readRows(object, `${frame} object`, objectCount);
        const houses = this.summary ? [] : await this.readRows(house, `${frame} house`, houseCount);
        const end = await this.nextLine();
        if (end === undefined || !footer.test(end)) {
            const lineNumber = this.lineNumber + (end === undefined ? 1 : 0);
            throw new Error(`${this.path}:${lineNumber}: expected ${frame} footer`);
        }
        return { header, objects, houses, digest: end.slice(2) };
    }
}

function changedField(expected, actual, names) {
    const index = expected.findIndex((value, index) => value !== actual[index]);
    if (index === -1) return undefined;
    return `${names[index]}: expected ${expected[index]}, actual ${actual[index]}`;
}

function changedRow(expected, actual, names, kind) {
    for (let index = 0; index < expected.length; ++index) {
        if (expected[index] === actual[index]) continue;
        const fields = expected[index].split(' ');
        const change = changedField(fields, actual[index].split(' '), names);
        return `${kind}[${index}] (expected ID ${fields[2]}) ${change}`;
    }
    return undefined;
}

function changedFrame(expected, actual) {
    const change = changedField(expected.header, actual.header, frameFields)
        || changedRow(expected.objects, actual.objects, objectFields, 'object')
        || changedRow(expected.houses, actual.houses, houseFields, 'house')
        || (expected.digest !== actual.digest && `digest: expected ${expected.digest}, actual ${actual.digest}`);
    if (change) return `frame ${expected.header[1]} ${change}`;
    return undefined;
}

// A live skirmish can accept a local order between two simulation ticks.
// Compare only movement requests here. The normal frame check stays strict.
async function* moves(path) {
    const pattern = linePattern('move-request', count, integer, integer, integer);
    for await (const line of readLines(path, 4096)) {
        if (!line.startsWith('move-request')) continue;
        if (!pattern.test(line)) throw new Error('invalid move-request in ' + path);
        yield line;
    }
}

async function compareMoves(expectedPath, actualPath) {
    const left = moves(expectedPath);
    const right = moves(actualPath);
    try {
        for (let i = 0; ; ++i) {
            const [a, b] = await Promise.all([left.next(), right.next()]);
            if (a.value !== b.value) {
                return `move request ${i + 1}: expected ${a.value ?? 'end'}, actual ${b.value ?? 'end'}`;
            }
            if (a.done) {
                console.log('MATCH: ' + i + ' recorded move requests');
                return undefined;
            }
        }
    } finally {
        await Promise.all([left.return(), right.return()]);
    }
}

async function compare(expectedPath, actualPath, limit, summary) {
    const expected = new TraceReader(expectedPath, summary);
    const actual = new TraceReader(actualPath, summary);
    let matched = 0;
    try {
        while (limit === undefined || matched < limit) {
            const [left, right] = await Promise.all([expected.readFrame(), actual.readFrame()]);
            if (!left || !right) {
                if (left) return `actual trace ended before frame ${left.header[1]}`;
                if (right) return `expected trace ended before frame ${right.header[1]}`;
                if (matched === 0) throw new Error('both traces are empty');
                if (limit !== undefined) return `both traces ended after ${matched} frame${matched === 1 ? '' : 's'} (requested ${limit})`;
                break;
            }
            const change = changedFrame(left, right);
            if (change) return change;
            ++matched;
        }
        console.log(`MATCH: ${limit === undefined ? '' : 'first '}${matched} frame record${matched === 1 ? '' : 's'}`);
        return undefined;
    } finally {
        await Promise.all([expected.lines.return(), actual.lines.return()]);
    }
}

try {
    const { values, positionals } = parseArgs({
        options: { frames: { type: 'string' }, summary: { type: 'boolean' }, moves: { type: 'boolean' } },
        allowPositionals: true,
    });
    const limit = values.frames === undefined ? undefined : Number(values.frames);
    const validLimit = limit === undefined || (Number.isSafeInteger(limit) && /^[1-9][0-9]*$/.test(values.frames));
    if (positionals.length !== 2 || !validLimit || (values.moves && (limit !== undefined || values.summary))) {
        throw new Error('usage: node compare_frame_traces.mjs [--frames N] [--summary] expected.trace actual.trace | --moves expected.effects actual.effects');
    }
    const difference = values.moves ? await compareMoves(...positionals) : await compare(...positionals, limit, values.summary);
    if (difference) {
        console.error(`DIFFER: ${difference}`);
        process.exitCode = 1;
    }
} catch (error) {
    console.error(`INVALID: ${error.message}`);
    process.exitCode = 2;
}
