"""Generate the private Xbox UI overlay from the player's unpacked game data."""

import argparse
from copy import deepcopy
from pathlib import Path
import xml.etree.ElementTree as ET


def write_xml(base, path, tree, encoding='utf-8'):
    dest = base / path
    dest.parent.mkdir(parents=True, exist_ok=True)
    ET.indent(tree, space='\t')
    tree.write(dest, encoding=encoding, xml_declaration=True)


def keep(parent, names):
    missing = set(names) - {node.tag for node in parent}
    if missing:
        raise ValueError(f'{parent.tag}: missing {sorted(missing)}')
    for node in list(parent):
        if node.tag not in names:
            parent.remove(node)


def menu_button(template, tag, x, y, width, height, text):
    node = deepcopy(template)
    node.tag = tag
    node.attrib.update(x=str(x), y=str(y), width=str(width), height=str(height), stretch='1')
    label = node.find('text')
    label.text = text
    if text == 'ui_xbox_bind_default':
        label.attrib.update(align='c', vert_align='c')
        node.set('stretch_background', '1')
    ET.SubElement(node, 'window_name').text = tag
    return node


def make_label(parent, template, tag, x, y, width, text):
    node = deepcopy(template)
    node.tag = tag
    node.attrib.update(x=str(x), y=str(y), width=str(width))
    node.find('text').text = text
    ET.SubElement(node, 'window_name').text = tag
    parent.append(node)
    return node


def options_layout(source):
    tree = ET.parse(source)
    root = tree.getroot()
    keep(root, ('back_video', 'background', 'rug_video', 'main_dialog', 'tab_video',
                'tab_sound', 'tab_gameplay', 'tab_controls', 'frame', 'frame_gameplay'))
    video = root.find('tab_video')
    names = ('gamma', 'contrast', 'brightness')
    keep(video, [prefix + name for name in names for prefix in ('cap_', 'track_')])
    for index, name in enumerate(names):
        for prefix in ('cap_', 'track_'):
            video.find(prefix + name).set('y', str(20 + index * 36))
    cap = deepcopy(video.find('cap_gamma'))
    cap.tag = 'cap_fov'
    cap.attrib.update(y='128', width='172')
    cap.find('text').text = 'ui_xbox_fov'
    video.append(cap)
    track = deepcopy(video.find('track_gamma'))
    track.tag = 'track_fov'
    track.attrib.update(y='128', step='1.5')
    track.find('options_item').set('entry', 'fov')
    ET.SubElement(track, 'window_name').text = track.tag
    video.append(track)
    fxaa = deepcopy(root.find('tab_gameplay/check_dist'))
    fxaa.tag = 'check_fxaa'
    fxaa.attrib.update(y='166', width='438')
    fxaa.find('options_item').attrib.update(entry='r1_fxaa', group='mm_opt_video')
    fxaa.find('text').text = 'ui_xbox_fxaa'
    ET.SubElement(fxaa, 'window_name').text = fxaa.tag
    video.append(fxaa)
    sound = root.find('tab_sound')
    keep(sound, ('cap_mastervolume', 'track_mastervolume', 'cap_musicvolume', 'track_musicvolume'))
    sound.find('cap_mastervolume/text').text = 'ui_xbox_game_volume'
    gameplay = root.find('tab_gameplay')
    keep(gameplay, ('cap_difficulty', 'list_difficulty', 'check_tips', 'check_crosshair',
                    'check_dyn_crosshair', 'check_show_weapon', 'check_dist'))

    controls = root.find('tab_controls')
    label = deepcopy(controls.find('cap_mousesens'))
    slider = deepcopy(controls.find('track_mousesens'))
    invert = deepcopy(controls.find('check_mouseinvert'))
    button = deepcopy(controls.find('btn_default'))
    controls.clear()
    for axis, y in (('x', '20'), ('y', '56')):
        cap = deepcopy(label)
        cap.tag = 'cap_look_' + axis
        cap.set('width', '172')
        cap.set('y', y)
        cap.find('text').text = 'ui_xbox_look_' + axis
        controls.append(cap)
        track = deepcopy(slider)
        track.tag = 'track_look_' + axis
        track.set('step', '0.05')
        track.set('y', y)
        track.find('options_item').set('entry', 'pad_look_' + axis)
        controls.append(track)
    invert.tag = 'check_invert_y'
    invert.set('y', '92')
    invert.set('width', '245')
    invert.find('text').text = 'ui_xbox_invert_y'
    controls.append(invert)
    acceleration = deepcopy(invert)
    acceleration.tag = 'check_look_acceleration'
    acceleration.set('y', '120')
    acceleration.find('options_item').set('entry', 'pad_look_acceleration')
    acceleration.find('text').text = 'ui_xbox_look_acceleration'
    ET.SubElement(acceleration, 'window_name').text = 'check_look_acceleration'
    controls.append(acceleration)
    make_label(controls, label, 'cap_aim_assist', 20, 154, 172, 'ui_xbox_aim_assist')
    modes = deepcopy(gameplay.find('list_difficulty'))
    modes.tag = 'list_aim_assist'
    modes.set('y', '154')
    modes.find('options_item').attrib.update(entry='pad_aim_assist', group='mm_opt_controls')
    ET.SubElement(modes, 'window_name').text = modes.tag
    controls.append(modes)
    perf = deepcopy(fxaa)
    perf.tag = 'check_performance'
    perf.set('y', '200')
    perf.find('options_item').set('entry', 'xr_performance')
    perf.find('text').text = 'ui_xbox_performance'
    perf.find('window_name').text = perf.tag
    video.append(perf)
    make_label(video, label, 'cap_frame_limit', 20, 234, 172, 'ui_xbox_frame_limit')
    limit = deepcopy(modes)
    limit.tag = 'list_frame_limit'
    limit.set('y', '234')
    limit.find('options_item').attrib.update(entry='xr_frame_limit', group='mm_opt_video')
    limit.find('window_name').text = limit.tag
    video.append(limit)
    rebind = menu_button(button, 'btn_rebind_open', 20, 195, 180, 29, 'ui_xbox_rebind')
    rebind.find('texture').text += '_e'
    controls.append(rebind)

    for tab in (video, sound, gameplay, controls):
        tab.append(menu_button(button, f'default_{tab.tag}', 298, 282, 156, 29,
                               'ui_xbox_bind_default'))

    bindings = ET.SubElement(root, 'tab_bindings')
    make_label(bindings, label, 'cap_bindings', 20, 15, 230, 'ui_xbox_rebind')
    make_label(bindings, label, 'cap_binding_page', 396, 15, 60, '')
    for row in range(1, 8):
        y = 44 + (row - 1) * 29
        make_label(bindings, label, f'bind_action_{row}', 24, y + 3, 264, '')
        binding = menu_button(button, f'bind_row_{row}', 302, y, 150, 27, '')
        binding.find('texture').text += '_e'
        bindings.append(binding)
    make_label(bindings, label, 'cap_bind_hint', 16, 252, 440, 'ui_xbox_bind_hint')
    bindings.append(menu_button(button, 'bind_clear', 332, 248, 124, 26, 'ui_xbox_bind_clear'))
    for tag, x, key in (
        ('bind_prev', 12, 'ui_xbox_bind_prev'),
        ('bind_next', 124, 'ui_xbox_bind_next'),
        ('bind_default', 236, 'ui_xbox_bind_default'),
        ('bind_return', 348, 'ui_xbox_bind_return'),
    ):
        bindings.append(menu_button(button, tag, x, 286, 108, 29, key))
    return tree


def credits_layout(source):
    tree = ET.parse(source)
    background = tree.getroot().find('global_wnd')
    # The original static artwork and small coal animation already cover the credits.
    for layer in background.findall('auto_static'):
        if layer.findtext('texture') == r'ui\ui_mm_credits_back':
            background.remove(layer)
    return tree


def prepare_keypad(source, overlay):
    layout_path = 'config/ui/ui_numpad_wnd.xml'
    layout = ET.parse(source / layout_path)
    for button in layout.getroot():
        if button.tag.startswith('btn_') and button.find('texture_h') is None:
            ET.SubElement(button, 'texture_h').text = button.findtext('texture_t')
    write_xml(overlay, layout_path, layout)

    script_path = Path('scripts/ui_numpad.script')
    script = (source / script_path).read_bytes()
    init = b'function numpad:InitControls()'
    if script.count(init) != 1:
        raise ValueError('Missing unique keypad initialisation')
    newline = b'\r\n' if init + b'\r\n' in script else b'\n'
    marker = b'    self:SetWindowName("xbox_code_panel")'
    (overlay / script_path).write_bytes(script.replace(init, init + newline + marker, 1))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source_gamedata', type=Path)
    cli.add_argument('overlay_gamedata', type=Path)
    args = cli.parse_args()
    source = args.source_gamedata.resolve(strict=True)
    overlay = args.overlay_gamedata.resolve()
    if overlay == source or overlay.is_relative_to(source):
        cli.error('Choose a separate output directory for the Xbox overlay.')
    menu = ET.parse(source / 'config/ui/ui_mm_main.xml')
    for page in menu.getroot():
        for button in page.findall('btn'):
            if button.get('name') in {'btn_quit', 'btn_multiplayer'}:
                page.remove(button)
    menu.getroot().find('static_version').attrib.update(x='55', y='699', width='310', height='28')
    write_xml(overlay, 'config/ui/ui_mm_main.xml', menu)
    write_xml(overlay, 'config/ui/ui_mm_opt.xml', options_layout(source / 'config/ui/ui_mm_opt.xml'))
    write_xml(overlay, 'config/ui/ui_credits.xml', credits_layout(source / 'config/ui/ui_credits.xml'))
    script = overlay / 'scripts/ui_mm_opt_main.script'
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_bytes(Path(__file__).with_name('menu_options.script').read_bytes())
    prepare_keypad(source, overlay)
    labels = {
        'fov': ('Поле зрения камеры', 'Camera field of view'),
        'performance': ('Счётчик FPS и свободной памяти', 'FPS and free memory'),
        'frame_limit': ('Лимит кадров', 'Frame limit'),
        'fps_30': ('30 FPS', '30 FPS'),
        'fps_60': ('60 FPS', '60 FPS'),
        'fps_free': ('Без лимита', 'Unlimited'),
        'fxaa': ('FXAA (экспериментально)', 'FXAA (experimental)'),
        'aim_assist': ('Помощь при прицеливании', 'Aim assist'),
        'aim_off': ('Выкл.', 'Off'),
        'aim_follow': ('Доводка', 'Target tracking'),
        'look_x': ('Чувствительность X', 'Look sensitivity X'),
        'look_y': ('Чувствительность Y', 'Look sensitivity Y'),
        'invert_y': ('Инверсия по Y', 'Invert Y'),
        'rebind': ('Кнопки геймпада', 'Controller bindings'),
        'game_volume': ('Громкость игры', 'Game volume'),
        'look_acceleration': ('Ускорение обзора', 'Look acceleration'),
        'bind_hint': ('A — назначить кнопку', 'A — assign a button'),
        'bind_capture': ('Нажмите или удерживайте кнопку. Удерживайте Back для отмены.',
                         'Press or hold a button. Hold Back to cancel.'),
        'bind_cancelled': ('Ввод отменён', 'Binding cancelled'),
        'bind_swapped': ('Назначения поменяны местами', 'Bindings swapped'),
        'bind_hold': ('удерж.', 'hold'),
        'bind_prev': ('Назад', 'Previous'),
        'bind_next': ('Далее', 'Next'),
        'bind_default': ('По умолчанию', 'Defaults'),
        'bind_return': ('К управлению', 'Controls'),
        'pad_left': ('Крест. влево', 'D-pad left'),
        'pad_right': ('Крест. вправо', 'D-pad right'),
        'pad_up': ('Крест. вверх', 'D-pad up'),
        'pad_down': ('Крест. вниз', 'D-pad down'),
        'action_jump': ('Прыжок', 'Jump'),
        'action_sprint': ('Спринт', 'Sprint'),
        'action_crouch': ('Сменить стойку', 'Cycle crouch'),
        'action_use': ('Использовать', 'Use'),
        'action_reload': ('Перезарядить', 'Reload'),
        'action_holster': ('Убрать оружие', 'Holster weapon'),
        'action_fire': ('Огонь', 'Fire'),
        'action_aim': ('Прицелиться', 'Aim'),
        'action_previous': ('Предыдущее оружие', 'Previous weapon'),
        'action_next': ('Следующее оружие', 'Next weapon'),
        'action_ammo': ('Сменить тип патронов', 'Change ammo type'),
        'action_firemode': ('Сменить режим огня', 'Change fire mode'),
        'action_launcher': ('Подствольник', 'Grenade launcher'),
        'action_grenade': ('Выбрать гранату', 'Select grenade'),
        'action_torch': ('Фонарик', 'Flashlight'),
        'action_nightvision': ('Ночное видение', 'Night vision'),
        'action_inventory': ('Инвентарь', 'Inventory'),
        'action_pda': ('КПК', 'PDA'),
        'action_menu': ('Игровое меню', 'Game menu'),
        'unbound': ('Не назначено', 'Unassigned'),
        'bind_clear': ('Снять бинд', 'Unassign'),
        'bind_pick_clear': ('A — снять назначение с действия', 'A — unassign an action'),
        'bind_menu_reserved': ('Кнопка игрового меню занята', 'Game menu binding is reserved'),
        'action_quicksave': ('Быстрое сохранение', 'Quick save'),
        'action_quickload': ('Быстрая загрузка', 'Quick load'),
        'action_lean_left': ('Выглянуть влево', 'Lean left'),
        'action_lean_right': ('Выглянуть вправо', 'Lean right'),
        'action_medkit': ('Использовать аптечку', 'Use medkit'),
        'action_bandage': ('Использовать бинт', 'Use bandage'),
        'action_drop': ('Выбросить предмет', 'Drop item'),
        'action_screenshot': ('Снимок экрана', 'Screenshot'),
        'action_map': ('Открыть карту', 'Open map'),
        'action_contacts': ('Открыть контакты', 'Open contacts'),
        'action_zoom_in': ('Приблизить прицел', 'Increase scope zoom'),
        'action_zoom_out': ('Отдалить прицел', 'Decrease scope zoom'),
    }
    for index, language in enumerate(('rus', 'eng')):
        table = ET.Element('string_table')
        for key, texts in labels.items():
            entry = ET.SubElement(table, 'string', id='ui_xbox_' + key)
            ET.SubElement(entry, 'text').text = texts[index]
        write_xml(overlay, f'config/text/{language}/st_xbox360_options.xml', ET.ElementTree(table), 'windows-1251')


if __name__ == '__main__':
    main()
