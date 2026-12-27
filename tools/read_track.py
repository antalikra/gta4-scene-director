"""Reads a SceneDirector track and shows how to use it.

    python tools/read_track.py crash.track.txt              what is inside
    python tools/read_track.py crash.track.txt crash.json   the same data as JSON
    python tools/read_track.py crash.track.txt red.csv red  one car or person as a table

In your own script:

    track = read('crash.track.txt')
    for frame in track['frames']:
        x, y = to_screen(track, frame, frame['bones']['red.driver']['head'])
"""
import csv, json, math, sys


def read(path):
    track, names = {'frames': []}, []
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        w = line.rstrip('\n').split('\t')
        if line.startswith('#') or not w[0]:
            continue
        try:
            if w[0] == 'scene': track['scene'] = w[1]
            elif w[0] == 'fps': track['fps'] = int(w[1])
            elif w[0] == 'picture': track['picture'] = [int(w[1]), int(w[2])]
            elif w[0] == 'stage': track['stage'] = [float(v) for v in w[1:5]]
            elif w[0] == 'bone_names': names = w[1:]
            elif w[0] == 'frame':
                v = [float(x) for x in w[2:]]
                track['frames'].append({'n': int(w[1]), 'film': v[0], 'game': v[1], 'eye': v[2:5], 'target': v[5:8], 'fov': v[8], 'cars': {}, 'people': {}, 'bones': {}})
            elif w[0] == 'car':
                v = [float(x) for x in w[2:]]
                track['frames'][-1]['cars'][w[1]] = {'at': v[:3], 'quaternion': v[3:7], 'speed': v[7]}
            elif w[0] == 'person':
                track['frames'][-1]['people'][w[1]] = {'ragdoll': w[2] == '1', 'at': [float(x) for x in w[3:6]]}
            elif w[0] == 'bones':
                v = [float(x) for x in w[2:]]
                if len(v) != 3 * len(names): raise ValueError('not all bones are there')
                track['frames'][-1]['bones'][w[1]] = {n: v[i * 3:i * 3 + 3] for i, n in enumerate(names)}
        except (ValueError, IndexError) as e:
            sys.exit(f'{path} line {number}: {e} (was the filming broken off?)')
    return track


def to_screen(track, frame, point):
    """The pixel where a point of the world is in the video, or None when it is behind the camera."""
    sub = lambda a, b: [p - q for p, q in zip(a, b)]
    dot = lambda a, b: sum(p * q for p, q in zip(a, b))
    unit = lambda a: [p / math.sqrt(dot(a, a)) for p in a]
    ahead = unit(sub(frame['target'], frame['eye']))
    right = unit([ahead[1], -ahead[0], 0])
    up = [right[1] * ahead[2], -right[0] * ahead[2], right[0] * ahead[1] - right[1] * ahead[0]]
    d = sub(point, frame['eye'])
    depth = dot(d, ahead)
    if depth <= 0.01:
        return None
    w, h = track['picture']
    scale = h / 2 / math.tan(math.radians(frame['fov']) / 2)
    return w / 2 + dot(d, right) / depth * scale, h / 2 - dot(d, up) / depth * scale


if __name__ == '__main__':
    if not 2 <= len(sys.argv) <= 4:
        sys.exit(__doc__)
    t = read(sys.argv[1])
    if len(sys.argv) == 2:
        last = t['frames'][-1]
        print(f"{t['scene']}: {len(t['frames'])} frames at {t['fps']} fps, picture {t['picture'][0]}x{t['picture'][1]}")
        print('cars:', ', '.join(last['cars']) or 'none', '| people:', ', '.join(last['people']) or 'none')
    elif len(sys.argv) == 3:
        json.dump(t, open(sys.argv[2], 'w', encoding='utf-8'))
    else:
        name = sys.argv[3]
        with open(sys.argv[2], 'w', newline='', encoding='utf-8') as f:
            out = csv.writer(f)
            out.writerow(['film', 'game', 'x', 'y', 'z'])
            rows = [[fr['film'], fr['game'], *(fr['cars'].get(name) or fr['people'].get(name))['at']] for fr in t['frames'] if name in fr['cars'] or name in fr['people']]
            if not rows:
                sys.exit(f'no car or person called {name}')
            out.writerows(rows)
