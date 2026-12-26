"""The mixer against sums made here. Opens Cemu for a few seconds."""
import cmath
import math
import os
import random
import struct
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import build

CASES, OUT = (os.path.join(build.SD, n) for n in ('ff4tay-mixer.bin', 'ff4tay-mixer-out.bin'))
ADPCM, PCM16, PCM8 = 0, 10, 25
FILTERED, LINEAR, SAME = 0, 1, 2
random.seed(4)


def signed(value, bits=16):
    return (value & (1 << bits) - 1 ^ 1 << bits - 1) - (1 << bits - 1)


def clamp(value):
    return max(-32768, min(32767, value))


def voice(**fields):
    """The 0x140 bytes. Those not given: running, on both sides at full volume, same rate, no loop."""
    out = bytearray(0x140)
    values = dict(rate_type=SAME, rate_filter=2, mix=3, running=1, stream=0, left=0x8000, left_delta=0, right=0x8000, right_delta=0, volume=0x8000, delta=0,
                  loops=0, format=PCM16, loop=0, end=0, at=0, scale=0, before=(0, 0), rate=0x10000, loop_scale=0, loop_before=(0, 0), low_pass=(0, 0, 0, 0), coefficients=[0] * 16)
    assert set(fields) <= set(values), fields
    values.update(fields)
    v = values
    for at, form, *what in ((0x08, '>2H', v['rate_type'], v['rate_filter']), (0x0C, '>I', v['mix']), (0x10, '>2H', v['running'], v['stream']),
                            (0x14, '>HhHh', v['left'], v['left_delta'], v['right'], v['right_delta']), (0x6A, '>Hh', v['volume'], v['delta']),
                            (0x6E, '>2H3I', v['loops'], v['format'], v['loop'], v['end'], v['at']), (0x7E, '>16h', *v['coefficients']),
                            (0xA0, '>H2h', v['scale'], *v['before']), (0xA6, '>I', v['rate']), (0xB4, '>H2h', v['loop_scale'], *v['loop_before']),
                            (0xBA, '>Hh2H', *v['low_pass'])):
        struct.pack_into(form, out, at, *what)
    return bytes(out)


COEFFICIENTS = [2048, 0, 0, 0, 3200, -1300, 1800, 200, 0, 0, 0, 0, 0, 0, 0, 0]
FRAMES = [bytes([scale << 0 | which << 4]) + bytes(random.randrange(256) for _ in range(7)) for which, scale in ((0, 6), (2, 7), (3, 5), (2, 8))]


def decoded(frames, before=(0, 0)):
    """The samples, and the two before each."""
    y1, y2 = before
    out, befores = [], []
    for frame in frames:
        c1, c2, scale = COEFFICIENTS[2 * (frame[0] >> 4)], COEFFICIENTS[2 * (frame[0] >> 4) + 1], 1 << (frame[0] & 15)
        for i in range(14):
            befores.append((y1, y2))
            nibble = signed(frame[1 + i // 2] >> (0 if i % 2 else 4), 4)
            y1, y2 = clamp((nibble * scale * 2048 + 1024 + c1 * y1 + c2 * y2) >> 11), y1
            out.append(y1)
    return out, befores


def nibble_of(sample):
    return sample // 14 * 16 + 2 + sample % 14


def sine(count, step, height=12000):
    return [round(height * math.sin(2 * math.pi * step * i)) for i in range(count)]


def pcm(samples):
    return struct.pack('>%dh' % len(samples), *samples)


NOISE = [random.randrange(-20000, 20000) for _ in range(960)]
ADPCM_DATA = b''.join(FRAMES)
RATES = {'low': (0.34, 2), 'same': (1.0, 2), 'high': (1.38, 0), 'middle': (1.1, 1)}


def cases():
    """{name: (blocks, voice, samples, timed)}"""
    all_ = {
        'pcm16': (10, voice(end=959), pcm(NOISE)),
        'pcm8': (1, voice(format=PCM8, end=95), bytes(n & 0xFF for n in range(96))),
        'adpcm': (1, voice(format=ADPCM, end=nibble_of(55), at=0, coefficients=COEFFICIENTS), ADPCM_DATA),
        'adpcm_loop': (2, voice(format=ADPCM, end=nibble_of(49), loops=1, loop=nibble_of(20), loop_scale=FRAMES[1][0], loop_before=decoded(FRAMES)[1][20],
                                at=2, scale=FRAMES[0][0], coefficients=COEFFICIENTS), ADPCM_DATA),
        'adpcm_stream': (1, voice(format=ADPCM, end=nibble_of(49), loops=1, loop=nibble_of(20), loop_scale=FRAMES[1][0], loop_before=(1, 2), stream=1,
                                  at=2, scale=FRAMES[0][0], coefficients=COEFFICIENTS), ADPCM_DATA),
        'pcm_loop': (2, voice(end=49, loops=1, loop=10), pcm(NOISE[:50])),
        'zeros_below': (1, voice(at=60, end=99, loops=1, loop=0), pcm([0] * 50 + NOISE[:50])),  # Ends in silence that lies before it.
        'volume': (2, voice(end=959, left=0x4000, left_delta=20, right=0x7000, right_delta=-30, mix=7, volume=0x6000, delta=-40), pcm(NOISE)),
        'no_ramp': (1, voice(end=959, left=0x4000, left_delta=20, mix=2), pcm(NOISE)),
        'low_pass': (1, voice(end=959, low_pass=(1, 500, 9000, 23767)), pcm(NOISE)),
        'linear': (1, voice(rate_type=LINEAR, rate=0x8000, end=959), pcm([i * 100 for i in range(200)])),
        'outside': (1, voice(at=0x4000000, end=0x4000100), pcm(NOISE)),
        'still': (2, voice(rate_type=FILTERED, rate=0, end=959), pcm(NOISE)),
        'timed': (1, voice(format=ADPCM, end=nibble_of(55), loops=1, loop=2, loop_scale=FRAMES[0][0], coefficients=COEFFICIENTS, rate_type=FILTERED, rate=0xFFFF), ADPCM_DATA, 1),
    }
    for name, (rate, which) in RATES.items():
        ratio = round(rate * 65536)
        count = int(ratio * 1920 / 65536) + 8
        for form, kind in (('filtered', FILTERED), ('linear', LINEAR)):
            all_['%s_%s' % (form, name)] = (20, voice(rate_type=kind, rate_filter=which, rate=ratio, end=count - 1), pcm(sine(count, 1000 / (32000 * ratio / 65536))))
        for hertz in (100, 3000, 6000):
            all_['tone_%s_%d' % (name, hertz)] = (20, voice(rate_type=FILTERED, rate_filter=which, rate=ratio, end=count - 1), pcm(sine(count, hertz / (32000 * ratio / 65536))))
    all_['backwards'] = (400, voice(at=50, end=10), pcm(NOISE))  # The last, so that it soon leaves the memory allowed.
    return all_


class MixerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = build.build_test('mixer_test', ['tests/mixer_test.c', 'src/log.c', 'src/sound/mixer.c'])
        todo = cases()
        with open(CASES, 'wb') as f:
            for blocks, a_voice, samples, *timed in todo.values():
                samples += bytes(-len(samples) % 16)
                f.write(struct.pack('>4I', blocks, len(samples), len(timed), 0) + a_voice + samples)
        try:
            cls.log = build.play(30, lambda log: 'mixer: ' in log, path)
            with open(OUT, 'rb') as f:
                data = f.read()
        finally:
            for name in (CASES, OUT):
                if os.path.exists(name):
                    os.remove(name)
        print([l for l in cls.log.splitlines() if 'voices' in l])
        cls.sound, cls.after, at = {}, {}, 0
        for name, (blocks, *_) in todo.items():
            left, right = [], []
            for _ in range(blocks):
                left += struct.unpack_from('>96i', data, at)
                right += struct.unpack_from('>96i', data, at + 384)
                at += 768
            cls.sound[name] = left, right
            cls.after[name] = data[at:at + 0x140]
            at += 0x140
        cls.finished = struct.unpack_from('>384h', data, at)

    def half(self, name, at, form='>H'):
        return struct.unpack_from(form, self.after[name], at)[0]

    def test_pcm(self):
        self.assertEqual(self.sound['pcm16'], (NOISE, NOISE))
        self.assertEqual(self.sound['pcm8'][0], [signed(n, 8) * 256 for n in range(96)])

    def test_adpcm(self):
        samples, _ = decoded(FRAMES)
        self.assertEqual(self.sound['adpcm'][0], samples + [0] * 40)
        self.assertEqual(self.half('adpcm', 0x10), 0)
        self.assertEqual(self.half('pcm16', 0x10), 0)

    def test_loop(self):
        samples, _ = decoded(FRAMES)
        expected = samples[:50]
        while len(expected) < 192:
            expected += samples[20:50]
        self.assertEqual(self.sound['adpcm_loop'][0], expected[:192])
        self.assertEqual(self.half('adpcm_loop', 0x10), 1)
        self.assertEqual(self.sound['pcm_loop'][0], (NOISE[:50] + NOISE[10:50] * 4)[:192])
        self.assertEqual(self.sound['zeros_below'][0], NOISE[10:50] + [0] * 50 + NOISE[:6])
        # A stream goes on from its own last samples.
        self.assertEqual(self.sound['adpcm_stream'][0][:50], samples[:50])
        self.assertNotEqual(self.sound['adpcm_stream'][0][50:80], samples[20:50])

    def tone(self, sound, hertz):
        """Its height, and how far below it all the rest is, in dB. Leaves out the start."""
        sound = sound[128:128 + 1600]
        turn = [cmath.exp(-2j * math.pi * hertz * i / 32000) for i in range(len(sound))]
        c = 2 * sum(s * t for s, t in zip(sound, turn)) / len(sound)
        rest = [s - (c * t.conjugate()).real for s, t in zip(sound, turn)]
        return abs(c), 20 * math.log10(abs(c) / math.sqrt(2) / max(1e-9, math.sqrt(sum(r * r for r in rest) / len(rest))))

    def test_rate(self):
        for name in RATES:
            for form, least in (('filtered', 38), ('linear', 25)):
                height, below = self.tone(self.sound['%s_%s' % (form, name)][0], 1000)
                with self.subTest(form=form, rate=name):
                    print('%s %s: height %.0f, rest %.1f dB below' % (form, name, height, below))
                    self.assertGreater(below, least)
                    self.assertLess(abs(20 * math.log10(height / 12000)), 1.5)

    def test_tones(self):
        for name in RATES:
            print(name, ['%d Hz %.1f dB (rest %.0f)' % (h, 20 * math.log10(t[0] / 12000), t[1]) for h in (100, 3000, 6000)
                         for t in [self.tone(self.sound['tone_%s_%d' % (name, h)][0], h)] if h < 16000 * RATES[name][0]])
            self.assertLess(abs(20 * math.log10(self.tone(self.sound['tone_%s_100' % name][0], 100)[0] / 12000)), 0.2)

    def test_linear(self):
        sound = self.sound['linear'][0]
        self.assertTrue(all(abs(b - a - 50) <= 1 for a, b in zip(sound[8:], sound[9:])), sound)

    def test_volume(self):
        left, right, volume = 0x4000, 0x7000, 0x6000
        expected = [], []
        for sample in NOISE[:192]:
            sample = sample * volume >> 15
            expected[0].append(sample * left >> 15)
            expected[1].append(sample * right >> 15)
            volume, left, right = volume - 40, left + 20, right - 30
        self.assertEqual(self.sound['volume'], expected)
        self.assertEqual([self.half('volume', at) for at in (0x14, 0x18, 0x6A)], [left, right, volume])
        self.assertEqual([self.half('volume', at, '>h') for at in (0x52, 0x5A)], [expected[0][-1], expected[1][-1]])
        self.assertEqual(self.sound['no_ramp'], ([0] * 96, NOISE[:96]))

    def test_low_pass(self):
        last, expected = 500, []
        for sample in NOISE[:96]:
            last = 9000 * sample + 23767 * last >> 15
            expected.append(last)
        self.assertEqual(self.sound['low_pass'][0], expected)

    def test_odd(self):
        self.assertEqual(self.sound['outside'][0], [0] * 96)
        self.assertEqual(self.half('outside', 0x10), 0)
        self.assertEqual(self.half('backwards', 0x10), 0)
        self.assertIn('astray 2', self.log)
        self.assertEqual(self.sound['still'][0], [0] * 192)
        self.assertEqual(self.half('still', 0x10), 1)  # As on the Wii: it stays where it is.

    def test_clip_and_final_volume(self):
        full, up = self.finished[:192], self.finished[192:]
        self.assertEqual(full[0::2], tuple(clamp(1000 * (i - 48)) for i in range(96)))
        self.assertEqual(set(full[1::2]), {20000})
        self.assertTrue(all(b >= a for a, b in zip(up[1::2], up[3::2])))
        self.assertLess(up[1], 300)
        self.assertGreater(up[-1], 19700)


if __name__ == '__main__':
    unittest.main()
