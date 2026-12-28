#!/usr/bin/env python3
"""Writes tools/map/map.json, the list of everything in the original, and from it
gfx/pictures.json, the tables of the program. Run it after a change here."""
import os

from orig import CODE, FILES, MAPS, ROOT, SRC, dump, pieces, rle

items = []


def add(name, kind, address, length, **more):
    places = [SRC[address + n] for n in range(length)]
    items.append(dict({'id': name, 'kind': kind, 'pieces': pieces(places), 'address': '0x%04X' % address, 'length': length}, **more))


def picture(name, address, width_bytes, height, used_by, kind='bitmap', **more):
    add(name, kind, address, width_bytes * height * more.get('count', 1), width_bytes=width_bytes, height=height, used_by=used_by, **more)


# ---- the disk ----
items.append({'id': 'disk/header', 'kind': 'dsk', 'pieces': [{'file': 1, 'offset': 0, 'length': 256}]})
items.append({'id': 'disk/track_headers', 'kind': 'dsk', 'pieces': [{'file': 1, 'offset': 256 + 4864 * n, 'length': 256} for n in range(15)]})
items.append({'id': 'disk/directory', 'kind': 'dsk', 'pieces': [{'file': 1, 'offset': 5376, 'length': 2048}]})
for name, (body, head, rest) in FILES.items():
    items.append({'id': 'header/' + name.lower(), 'kind': 'plus3dos', 'pieces': pieces(head)})
    items.append({'id': 'rest/' + name.lower(), 'kind': 'filler', 'pieces': pieces(rest)})
items.append({'id': 'disk/loader', 'kind': 'basic', 'pieces': pieces(FILES['DISK'][0])})
items.append({'id': 'loading/screen', 'kind': 'screen', 'pieces': pieces(FILES['SCREEN'][0])})

items.append({'id': 'disk/old_loader', 'kind': 'basic', 'pieces': [{'file': 1, 'offset': 63744, 'length': 1024}]})

# ---- the tracks ----
for n in range(3):
    add('map/track%d' % n, 'track', MAPS + 1920 * n, 1920, used_by='track_new, 0xD9CB')
add('map/track3', 'track', 0x6A00, 1920, used_by='track_new, 0xD9CB')
add('map/rest', 'filler', MAPS + 5760, 1152)

# ---- the pictures ----
WAYS = ('up', 'up_right', 'right', 'down_right', 'down', 'down_left', 'left', 'up_left')
for kind in range(3):
    for way in range(8):
        for shift in range(2):
            picture('rival/%s%d_%s' % (('bmx', 'cart', 'trike')[kind], shift, WAYS[way]), 0x718D + 72 * (kind * 16 + way * 2 + shift), 3, 24, 'draw_rival, 0xF622')
for n in range(3):
    picture('player/fall%d' % n, 0x7F0D + 72 * n, 3, 24, 'draw_fall, 0xF61D')
for way in range(8):
    for shift in range(8):
        picture('player/%s%d' % (WAYS[way], shift), 0x9980 + 72 * (way * 8 + shift), 3, 24, 'draw_player, 0xF634')
for n, name in enumerate(('face0', 'face1', 'face2', 'face3', 'player')):
    picture('face/' + name, 0x7FE5 + 160 * n, 5, 32, 'face_put, 0xDE32, from the table at 0xDD86')
picture('face/nobody', 0xC260, 5, 32, 'face_put, 0xDE32')
PEOPLE = ('boy0', 'boy1', 'lady0', 'lady1', 'man0', 'man1', 'roo0', 'roo1', 'dog0', 'dog1', 'post0', 'post1', 'post2', None, 'puddle', 'lunch', 'film', 'sweet',
          'bone', 'points', 'car0', 'car1', 'car2', 'car3')
for n, name in enumerate(PEOPLE):
    for shift in range(2):
        a = 0x9080 + 48 * (n * 2 + shift)
        if name is None:
            add('people/none%d' % shift, 'zeros', a, 48)
        else:
            picture('people/%s_%d' % (name, shift), a, 2, 24, 'draw_person, 0xF5DB')
picture('scenery/tiles', 0xB300, 2, 16, 'tile drawing, 0xF8F5', kind='font', count=92)
picture('font/characters', 0xBE98, 1, 8, 'print, 0xE85A and 0xE873', kind='font', count=121)
add('logo/logo', 'raster', 0x8D14, 0x9080 - 0x8D14, width_bytes=24, height=40, used_by='logo_put, 0xE7EA')

# ---- colours, sound ----
add('colours/race', 'attributes', 0x8305, 768, used_by='level_start, 0xE1AB')
add('colours/menu', 'attributes', 0x8C12, 255, used_by='menu, 0xE132')
add('sound/tune_code', 'code', 0x8605, 0x86D9 - 0x8605)
add('sound/tune_periods', 'bytes', 0x86D9, 0x870E - 0x86D9)
add('sound/voice1', 'voice', 0x870E, 0x8890 - 0x870E, used_by='tune, 0x8605')
add('sound/voice2', 'voice', 0x8890, 0x8A12 - 0x8890, used_by='tune, 0x8605')
add('sound/effects', 'tones', 0xDD10, 0xDD33 - 0xDD10, used_by='note_next, 0xDD33')
add('sound/end', 'tones', 0xD957, 7, used_by='tune_end, 0xD986')

# ---- the rules ----
add('state/objects', 'state', 0x8A12, 512)
add('level/table', 'levels', 0xDAC1, 0xDB97 - 0xDAC1, used_by='track_new, 0xD9CB')
for n, (a, b) in enumerate(((0xDB97, 0xDBE1), (0xDBE1, 0xDC2B), (0xDC2B, 0xDC75), (0xDC75, 0xDCBF))):
    add('people_list/track%d' % n, 'people', a, b - a, used_by='people_put, 0xDA72')
add('gate_list/all', 'gates', 0xEE2B, 0xEEC1 - 0xEE2B, used_by='gate_next, 0xEEC1 and 0xEF69')
add('route/people', 'route', 0xF034, 0xF049 - 0xF034, used_by='walk, 0xF276')
add('route/directions', 'directions', 0xF049, 0xF067 - 0xF049, used_by='walk, 0xF276')
add('route/rivals', 'route', 0xF067, 0xF23C - 0xF067, used_by='walk, 0xF276')
add('route/pace', 'pace', 0xF23C, 0xF271 - 0xF23C, used_by='walk, 0xF276')
add('level/starts', 'starts', 0xE1FE, 0xE2BE - 0xE1FE, used_by='rivals_put, 0xE308')
add('level/state', 'state', 0xE385, 0xE41B - 0xE385, used_by='level_new, 0xE2BE')

# ---- texts ----
for name, a in (('completed', 0xD913), ('keys', 0xDEFD), ('scores', 0xE563), ('panel', 0xE606), ('menu', 0xE6F8), ('game_over', 0xE787), ('continue', 0xE79E), ('wait', 0xEC02),
                ('start', 0xEC15), ('speed', 0xE474), ('people', 0xE4A0), ('rivals', 0xE4B9)):
    add('text/' + name, 'strings', a, rle(a + 4)[1] - a, used_by='print, 0xE7CE' if name != 'panel' else 'panel, 0xE807')
add('text/use_controls', 'text', 0xE04E, 21, used_by='name_enter, 0xDF81')
add('text/press_any', 'text', 0xE039, 21, used_by='name_enter, 0xDF81')
add('text/letters', 'text', 0xFB4A, 0xFB72 - 0xFB4A, used_by='key_wait, 0xFB92')

# ---- code, from each address up to the next item ----
CODE_AT = {
    0xD720: 'start', 0xD740: 'main', 0xD77A: 'pass_draw', 0xD92A: 'race_won', 0xD95E: 'end_tables', 0xD965: 'game_over', 0xD986: 'tune_end', 0xD99A: 'fade_out',
    0xD9C7: 'track_order', 0xD9CB: 'track_new', 0xDA62: 'items_put', 0xDA72: 'people_put', 0xDCBF: 'score', 0xDCC7: 'score_add', 0xDCE7: 'score_put',
    0xDD33: 'note_next', 0xDD54: 'position_put', 0xDD7E: 'face_places', 0xDD86: 'face_table', 0xDD90: 'faces_clear', 0xDDA7: 'faces_end', 0xDDDD: 'face_lap',
    0xDDFD: 'face_finish', 0xDE32: 'face_put', 0xDE59: 'keys_define', 0xDEF1: 'keys_table', 0xDF81: 'name_enter', 0xE063: 'score_digits', 0xE069: 'score_enter',
    0xE0F7: 'scores_show', 0xE117: 'menu', 0xE197: 'game_new', 0xE1A8: 'level_start', 0xE1D4: 'keys_sinclair', 0xE1DE: 'keys_keyboard', 0xE1E8: 'keys_set',
    0xE2BE: 'level_new', 0xE41B: 'menu_ground', 0xE4D4: 'options', 0xE529: 'option_ask', 0xE7C0: 'print_plain', 0xE7CE: 'print', 0xE7E5: 'logo_put_menu', 0xE7EA: 'logo_put',
    0xE807: 'panel', 0xE813: 'rle', 0xE85A: 'char_panel', 0xE873: 'char_tall', 0xE8AC: 'char_raster', 0xE8DB: 'face_clock', 0xE8F4: 'pass_rest', 0xE928: 'anim',
    0xE938: 'cam', 0xE955: 'player_move', 0xE9C1: 'steer', 0xEA32: 'steer_table', 0xEA5E: 'bits', 0xEA66: 'energy_end', 0xEA85: 'energy_move', 0xEAD0: 'fall_start',
    0xEAF6: 'fall', 0xEB29: 'people_meet', 0xEBDF: 'blink', 0xEC32: 'intro', 0xECBC: 'solid', 0xED60: 'char_put', 0xED7D: 'gate_check', 0xEEC1: 'gate_back',
    0xEF69: 'gate_forward', 0xF00E: 'tile_place', 0xF018: 'lap_new', 0xF271: 'walk', 0xF397: 'cam_edges', 0xF409: 'cam_table', 0xF435: 'faster', 0xF4DE: 'things_draw',
    0xF564: 'draw_wide', 0xF5B0: 'draw_post', 0xF5DB: 'draw_person', 0xF61D: 'draw_fall', 0xF622: 'draw_rival', 0xF634: 'draw_player', 0xF680: 'cam_move',
    0xF821: 'edge_left', 0xF864: 'edge_right', 0xF8A6: 'edge_top', 0xF8CF: 'edge_bottom', 0xF8F5: 'tiles_put', 0xF96B: 'scroll_up_down', 0xFA88: 'scroll_left',
    0xFAE9: 'scroll_right', 0xFB92: 'key_wait', 0xFBBE: 'player_state', 0xF4CE: 'words', 0xE4A0 - 3: 'option_end',
}
END = 0x6978 + 38280
used = set()
for it in items:
    if 'address' in it and int(it['address'], 16) >= CODE:
        a = int(it['address'], 16)
        used |= set(range(a, a + it['length']))
for a, name in sorted(CODE_AT.items()):
    n = a
    while n < END and n not in used and (n == a or n not in CODE_AT):
        n += 1
    if n > a:
        add('code/' + name, 'code', a, n - a)
        used |= set(range(a, n))
# Memory that the game fills, or that is left from its making.
for n, (a, b) in enumerate(((0x6978, 0x6A00), (0x7180, 0x718D), (0x8C12 - 16, 0x8C12), (0x8D11, 0x8D14), (0xAB80, 0xB300), (0xC300, 0xD720), (0xFB72, 0xFB92), (0xFBC2, END))):
    a = max(a, 0x6978)
    while a < b and a in used:
        a += 1
    n2 = a
    while n2 < b and n2 not in used:
        n2 += 1
    if n2 > a:
        add('unused/%d' % n, 'filler', a, n2 - a)
        used |= set(range(a, n2))

# ---- gfx/pictures.json ----
SHOWN = [i for i in items if i['kind'] in ('bitmap', 'font') and (
    i['id'].startswith(('rival/bmx0', 'rival/cart0', 'rival/trike0', 'player/fall', 'face/')) or
    i['id'] in ['player/%s0' % w for w in WAYS] or
    i['id'] in ['people/%s_0' % p for p in ('boy0', 'boy1', 'lady0', 'lady1', 'man0', 'man1', 'roo0', 'roo1', 'dog0', 'dog1', 'lunch', 'film', 'sweet', 'bone', 'points')])]
SETS = {'face': 'panel'}
pictures = []
for i in SHOWN:
    group = i['id'].split('/')[0]
    pictures.append({'id': i['id'], 'region': 'game', 'address': i['address'], 'kind': 'bitmap', 'width_bytes': i['width_bytes'], 'height': i['height'], 'sets': [SETS.get(group, 'things')]})
for n, name in enumerate(('a', 'b', 'c')):          # 32 tiles, one page, each
    pictures.append({'id': 'scenery/' + name, 'region': 'game', 'address': '0x%04X' % (0xB300 + 1024 * n), 'kind': 'bitmap', 'width_bytes': 2,
                     'height': 512 if n < 2 else 28 * 16, 'sets': ['tiles']})
NAMED = {i['id']: i for i in items}
data = [('track0', 'maps', 'map/track0', 5760), ('logo', 'game', 'logo/logo', None), ('font', 'game', 'font/characters', None), ('voice1', 'game', 'sound/voice1', None),
        ('voice2', 'game', 'sound/voice2', None), ('periods', 'game', 'sound/tune_periods', None)]
game = pieces(FILES['GAME'][0])
maps = pieces(FILES['MAP1234'][0])
tables = {
    'regions': [{'name': 'game', 'page': 48, 'first': '0x%04X' % CODE, 'pieces': game}, {'name': 'maps', 'page': 53, 'first': '0x4000', 'pieces': maps}],
    'groups': [{'name': 'game', 'region': 'game', 'page': 54, 'pages': 9, 'pictures': ['scenery', 'player', 'rival', 'people', 'face']},
               {'name': 'maps', 'region': 'maps', 'page': 63, 'pages': 0, 'pictures': []}],
    'sets': [{'name': 'tiles', 'first': 0, 'count': 256}, {'name': 'things', 'first': 0, 'count': 256}, {'name': 'panel', 'first': 0, 'count': 256}],
    'pictures': pictures,
    'data': [{'id': i, 'region': r, 'address': NAMED[n]['address'], 'length': k or NAMED[n]['length']} for i, r, n, k in data],
}
dump(os.path.join(ROOT, 'tools', 'map', 'map.json'), items)
dump(os.path.join(ROOT, 'gfx', 'pictures.json'), tables)
print(len(items), 'items,', len(pictures), 'pictures')
