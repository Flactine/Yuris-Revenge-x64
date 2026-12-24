# SPDX-License-Identifier: GPL-3.0-or-later
"""Check complete state-trace frames from an uninterrupted run and its resume."""
from argparse import ArgumentParser
from pathlib import Path


def frames(path, first, last, kinds):
    frame = None
    state = {}
    with path.open(encoding="utf-8", errors="surrogateescape") as stream:
        for line in stream:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "F":
                if frame is not None and first <= frame <= last:
                    yield frame, state
                frame = int(fields[1])
                state = {}
                if frame > last:
                    return
                continue
            if frame is None or frame < first:
                continue
            tag, obj = fields[:2]
            if tag == "U":
                if not kinds or fields[2] in kinds:
                    if obj in state:
                        raise ValueError(f"frame {frame}, repeated object {obj}")
                    state[obj] = [line.rstrip()]
            elif obj in state:
                state[obj].append(line.rstrip())
    # A forced stop may leave the last frame incomplete. Require a successor.


def compare(reference, resume, first, last, kinds):
    left = frames(reference, first, last, kinds)
    right = frames(resume, first, last, kinds)
    totals = dict.fromkeys("ULBC", 0)
    for expected in range(first, last + 1):
        f, original = next(left, (None, None))
        g, restored = next(right, (None, None))
        if f != expected or g != expected or not original:
            raise ValueError(f"missing frame {expected} or empty selection ({f}, {g})")
        if original != restored:
            for obj in sorted(original.keys() | restored.keys()):
                if original.get(obj) != restored.get(obj):
                    raise ValueError(f"frame {f}, object {obj}: {original.get(obj)} != {restored.get(obj)}")
        for rows in original.values():
            for row in rows:
                totals[row[0]] += 1
    if next(left, None) or next(right, None):
        raise ValueError("duplicate frames")
    return totals


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("resume", type=Path)
    parser.add_argument("first", type=int)
    parser.add_argument("last", type=int)
    parser.add_argument("--types", nargs="+", default=[])
    args = parser.parse_args()
    if not 0 <= args.first <= args.last:
        parser.error("invalid frame range")
    print(args.first, args.last, compare(args.reference, args.resume, args.first, args.last, set(args.types)))
