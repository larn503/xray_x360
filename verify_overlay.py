"""Verify fixed port files and the player's localized credits before installation."""
import hashlib
import xml.etree.ElementTree as ET

CREDITS = 'config/ui/ui_credits.xml'


def verify_credits(source, result):
    # Compare against this edition. Only the looping background may disappear.
    try:
        original = ET.parse(source).getroot()
        generated = ET.parse(result).getroot()
    except ET.ParseError as exc:
        raise ValueError(f'{CREDITS}: invalid XML: {exc}') from exc

    backgrounds = original.findall('global_wnd')
    if (original.tag != 'credits_seq' or len(backgrounds) != 1
            or original.find('item/main_wnd/auto_static/text') is None):
        raise ValueError(f'{CREDITS}: unexpected credits layout.')
    background = backgrounds[0]
    videos = [layer for layer in background.findall('auto_static')
              if layer.findtext('texture') == r'ui\ui_mm_credits_back']
    if len(videos) != 1 or len(videos[0]) != 1:
        raise ValueError(f'{CREDITS}: expected one dedicated credits video layer.')
    background.remove(videos[0])

    # Match the generator's indentation, preserving text, attributes and order.
    ET.indent(original, space='\t')
    ET.indent(generated, space='\t')
    if ET.tostring(original) != ET.tostring(generated):
        raise ValueError(f'{CREDITS}: unexpected change outside the credits video layer.')


def verify_overlay(source, overlay, expected):
    files = {f.relative_to(overlay).as_posix(): f for f in overlay.rglob('*') if f.is_file()}
    mismatch = files.keys() ^ (expected.keys() | {CREDITS})
    for name in expected.keys() & files.keys():
        if hashlib.sha256(files[name].read_bytes()).hexdigest() != expected[name]:
            mismatch.add(name)
    if mismatch:
        raise ValueError('Different overlay or game edition: ' + ', '.join(sorted(mismatch)))
    verify_credits(source / CREDITS, files[CREDITS])
    print(f'PASS: {len(expected)} SHA-256 checks and localized credits verified.')
