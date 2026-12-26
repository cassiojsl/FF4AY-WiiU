"""Compares two recordings of the same scene, ours and one Dolphin made of the original (its option to dump the audio).

Usage:  python tools/compare_sound.py ours.wav original.wav [seconds]
Finds where one starts in the other, then says how far apart they drift, how alike the waves are and how loud each band is.
"""
import cmath
import math
import statistics
import sys

from build import recording

RATE = 32000
BANDS = [(100, 200), (200, 400), (400, 800), (800, 1600), (1600, 3200), (3200, 6400), (6400, 10000), (10000, 15000)]


def envelope(samples, size):
    return [sum(map(abs, samples[i:i + size])) for i in range(0, len(samples) - size + 1, size)]


def likeness(a, b):
    """1 for the same shape, 0 for nothing in common."""
    ab, aa, bb = (math.sumprod(x, y) for x, y in ((a, b), (a, a), (b, b)))
    return ab / math.sqrt(aa * bb) if aa and bb else 0


def find(piece, whole, places):
    """The place in `whole` most like `piece`, and how alike they are."""
    return max((likeness(piece, whole[p:p + len(piece)]), p) for p in places if 0 <= p <= len(whole) - len(piece))[::-1]


def fft(x):
    if len(x) == 1:
        return x
    even, odd = fft(x[0::2]), fft(x[1::2])
    turned = [cmath.exp(-2j * math.pi * k / len(x)) * o for k, o in enumerate(odd)]
    return [e + t for e, t in zip(even, turned)] + [e - t for e, t in zip(even, turned)]


WINDOW = [0.5 - 0.5 * math.cos(2 * math.pi * i / 2048) for i in range(2048)]


def bands(samples):
    power = [abs(v) ** 2 for v in fft([s * w for s, w in zip(samples, WINDOW)])[:1024]]
    return [sum(power[low * 2048 // RATE:high * 2048 // RATE]) for low, high in BANDS]


def compare(ours, theirs, seconds=10):
    """`ours` and `theirs` are (left, right)."""
    small = 96
    a, b = envelope(ours[0], small), envelope(theirs[0], small)
    length = int(seconds * RATE / small)
    skip = next(i for i, v in enumerate(a) if v > 50 * small)
    a = a[skip:skip + length]
    level = statistics.fmean(a)
    a = [v - level for v in a]
    mean = statistics.fmean(b)
    coarse, _ = find(a, [v - mean for v in b], range(len(b)))
    start, shift = skip * small, (coarse - skip) * small

    def fine(at, around, reach):
        piece = ours[0][at:at + 4096]
        place, alike = find(piece, theirs[0], range(at + around - reach, at + around + reach + 1))
        return place - at, alike
    loudest = max(range(start, start + RATE, 4096), key=lambda i: sum(map(abs, ours[0][i:i + 4096])))
    first, alike = fine(loudest, shift, 400)
    at = min(start + int(seconds * RATE), len(ours[0])) - 8192
    last, alike_last = fine(at, first, 400)
    rows = []
    for i in range(start, at, max(1600, (at - start) // 200)):
        for side in (0, 1):
            x, y = ours[side][i:i + 2048], theirs[side][i + first:i + first + 2048]
            if len(x) == len(y) == 2048 and sum(map(abs, y)) > 300 * 2048:
                rows.append([10 * math.log10((p + 1) / (q + 1)) for p, q in zip(bands(x), bands(y))])
    return {'shift': first, 'alike': alike, 'alike at the end': alike_last, 'drift': (last - first) / (at - loudest),
            'dB': [statistics.median(r[b] for r in rows) for b in range(len(BANDS))],
            'jump': [max(abs(q - p) for p, q in zip(s, s[1:])) for s in (ours[0][start:at], theirs[0][start + first:at + first])]}


def main():
    result = compare(recording(sys.argv[1]), recording(sys.argv[2]), float(sys.argv[3]) if len(sys.argv) > 3 else 10)
    for name, value in result.items():
        print('%-17s' % name, ' '.join('%.2f' % v for v in value) if isinstance(value, list) else '%.5f' % value)


if __name__ == '__main__':
    main()
