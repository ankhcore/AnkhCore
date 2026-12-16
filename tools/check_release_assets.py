"""Release asset gate for embedded resources: every file referenced by src/app.rc and src/setup.rc must
be on the allowlist below (status "ship" in docs/ASSETS.md). Exit 2 lists the offenders.

  check_release_assets.py
"""
import os, re, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
# file referenced by a .rc -> reason it may ship (keep in step with docs/ASSETS.md)
ALLOWED = {
    'res/ankh.ico': 'official AnkhCore mark (ship)',
    'res/ankh256.png': 'official AnkhCore mark, 256 px frame of res/ankh.ico (ship)',
    'res/brand_logo.png': 'official AnkhCore logo (transparent), copy of D:/Ankh core/Ankhcore Desigen/logo.png (ship, owner 2026-11-14; replaces brand_logo.jpg)',
    'res/brand_background.png': 'Main Window and Candy background, sharp original supplied 2026-11-16, see docs/ASSETS.md (ship, D44: owner accepts the trademark risk)',
    'res/bglogo.png': 'first picture of the installer opening (ship, owner 2026-11-28; see the trademark note in docs/ASSETS.md)',
    'res/anubis_name.png': 'the name Anubis in hieroglyphs, from the picture the owner sent (ship, owner 2026-12-14; source licence not given)',
    'res/intro.png': 'second picture of the installer opening (ship, owner 2026-11-28)',
    'res/frost_frame.png': 'winter frost frame made from the picture the owner sent (ship, owner 2026-12-10; source licence not given)',
    'app.manifest': 'own file',
    'setup.manifest': 'own file',
    'payload.bin': 'core payload, gated by tools/pack_payload.py',
}


# 4.1.0.4: the browser toolkit (owner's own code; WA-JS under Apache 2.0, see installer/THIRD-PARTY-NOTICES.txt)
for _f in ('ankh-bg.jpg', 'background.js', 'offscreen.html', 'offscreen.js', 'blur.css', 'config.js', 'content.js', 'dark.js', 'fb.js', 'glow.js', 'manifest.json', 'page.js', 'popup-links.js', 'popup.html', 'theme.js', 'wa-panel.js', 'wa-theme.js'):
    ALLOWED['webext/' + _f] = 'AnkhCore browser toolkit (ship, owner 2026-12-09)'
for _f in ('LICENSE', 'wppconnect-wa.js', 'wppconnect-wa.js.LICENSE.txt'):
    ALLOWED['webext/vendor/' + _f] = '@wppconnect/wa-js, Apache 2.0 (ship with notice, owner 2026-12-09)'
for _f in ('toolkit-content.js', 'toolkit-shared.js', 'toolkit-ui.js', 'toolkit-worker.js', 'toolkit.css', 'toolkit.html'):
    ALLOWED['webext/' + _f] = 'AnkhCore browser toolkit 0.8 (first-party code)'
for _f in ('icons/thoth16.png', 'icons/thoth32.png', 'icons/thoth48.png', 'icons/thoth128.png'):
    ALLOWED['webext/' + _f] = 'Thoth icon made from the picture the owner sent (ship, owner 2026-12-14; source licence not given)'

def main():
    bad = []
    for rc in ('app.rc', 'setup.rc'):
        text = open(os.path.join(REPO, 'src', rc), encoding='utf-8').read()
        for m in re.finditer(r'^\s*\S+\s+(?:RCDATA|ICON|RT_MANIFEST|BITMAP)\s+"([^"]+)"', text, re.M):
            f = m.group(1).replace('\\', '/')
            if f not in ALLOWED:
                bad.append(f'{rc}: {f}')
            else:
                print(f'ok   {rc}: {f}  ({ALLOWED[f]})')
    if bad:
        print('REFUSED (not cleared for release in docs/ASSETS.md):\n  ' + '\n  '.join(bad))
        sys.exit(2)
    print('release resources: all cleared')


if __name__ == '__main__':
    main()
