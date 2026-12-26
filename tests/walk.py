"""Scripts for the game from its first start: keys, each held for some frames and followed by a pause."""
# key: (buttons of the Wii Remote on its side, frames held, frames after)
KEYS = {'d': ('1', 8, 12), 'u': ('2', 8, 12), 'l': ('8', 8, 12), 'r': ('4', 8, 12), 'D': ('1', 4, 14), 'U': ('2', 4, 14), 'L': ('8', 4, 14), 'R': ('4', 4, 14),
        'A': ('100', 6, 60), 'a': ('100', 6, 30), 'B': ('200', 6, 50), 'M': ('800', 6, 60), 'E': ('4', 60, 0), 'N': ('2', 60, 0)}
# Through the title and the introduction to the deck of the airship, where control is the player's.
OPENING = ['%d press 100 6' % f for f in (
    800, 950, 1102, 1432, 1762, 2092, 2422, 2752, 3082, 3412, 3744, 4074, 4406, 4736, 5068, 5398, 5730, 5900)]
TO_THE_ISLAND = 'dddRAaaLAaaullllDRAaauurrURAaaUA' + 'a' * 122
TO_THE_MAP = TO_THE_ISLAND + 'EE.EEE.NN.'


def walk(keys, start=5990):
    """The orders for the keys, and the last picture's name. '.' waits a second, '!' takes a picture named by its frame."""
    orders, frame, last = ['1 fast'] + OPENING, start, None
    for key in keys:
        if key == '!':
            last = 's%d' % frame
            orders.append('%d shot %s' % (frame, last))
            frame += 3
        elif key == '.':
            frame += 60
        else:
            buttons, held, after = KEYS[key]
            orders.append('%d press %s %d' % (frame, buttons, held))
            frame += held + after
    return '\n'.join(orders) + '\n', last
