"""Runs the NEX in MAME from an SD card image, for the tests of this folder.

PINESY                 the emulator, MAME's tbblue with -- before its options
PINESY_HARNESS         the folder of pinesy-harness, which makes the card
PINESY_HARNESS_IMAGES  a folder for the card images, outside the project
GAUNTLET_NEX           the NEX. Default: the release build
"""
import os
import subprocess
import sys
import tempfile

TOP = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))


def need(name, what):
    v = os.environ.get(name)
    if not v:
        raise SystemExit('set %s: %s' % (name, what))
    return v


def nex():
    return os.path.abspath(os.environ.get('GAUNTLET_NEX', os.path.join(TOP, 'build', 'release', 'Gauntlet.nex')))


def run(script, seconds, wall=75, extra=(), **env):
    """Starts the NEX like a player, from NextZXOS, with a Lua script that has
    the values of env as GAUNTLET_*. Returns the output of MAME."""
    sys.path.insert(0, need('PINESY_HARNESS', 'the folder of pinesy-harness'))
    import mkimage
    e = dict(os.environ, SDL_VIDEODRIVER='dummy')
    e.update({'GAUNTLET_' + k: str(v) for k, v in env.items()})
    e['GAUNTLET_MAP'] = os.path.join(os.path.dirname(nex()), 'tmp', 'Gauntlet.map')
    with tempfile.TemporaryDirectory(dir=need('PINESY_HARNESS_IMAGES', 'a folder for card images')) as d:
        card = os.path.join(d, 'sd.img')
        mkimage.make_image(card, ['.cd "/gaunt"', '.nexload Gauntlet.nex'],
                           [(nex(), '/gaunt/Gauntlet.nex'), (os.path.join(TOP, 'original', 'Gauntlet.dsk'), '/gaunt/Gauntlet.dsk')])
        cmd = [need('PINESY', 'the emulator')] + ['--'] * ('pinesy' in os.path.basename(os.environ['PINESY']).lower())
        cmd += ['tbblue', '-hard1', card, '-video', 'none', '-sound', 'none', '-nothrottle', '-skip_gameinfo', '-noplugins',
                '-seconds_to_run', str(seconds), '-autoboot_script', script, '-autoboot_delay', '0', '-cfg_directory', d,
                '-nvram_directory', d, '-snapshot_directory', e.get('GAUNTLET_SNAPS', d)] + list(extra)
        try:
            return subprocess.run(cmd, env=e, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=wall, text=True).stdout
        except subprocess.TimeoutExpired:
            return 'took over %d s' % wall
