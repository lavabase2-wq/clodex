"""Installe le logo de Clodex : variante 11 (dégradé continu Claude -> blanc, logos sombres dans les têtes).

Usage (depuis la racine du projet) :
  python tools/install_logo.py tools/logo-dessin.png
Écrit res/app.ico, res/logo512.png, res/logo128.png, res/logo-figures.png, res/logo.svg
et met à jour le symbole #i-clodex de ui/index.html. Les autres variantes restent dans res/variantes/.
"""
import base64
import io
import re
import runpy
import sys

src = sys.argv[1]
sys.argv = ['logo_variants.py', src, 'tools/logo-glyphs.png', 'res/variantes']
G = runpy.run_path('tools/logo_variants.py')
fig = G['figures'](G['continuous'](G['CLAUDE'], G['WHITE']), None, head_cols=(G['DARK'], G['DARK']))
tile = lambda size: G['tile'](fig, G['DARK'], size=size, pad=0.06)

tile(256).save('res/app.ico', sizes=[(s, s) for s in (256, 128, 64, 48, 32, 24, 16)])
tile(512).save('res/logo512.png')
tile(128).save('res/logo128.png')
fig.save('res/logo-figures.png')

with open('res/logo512.png', 'rb') as f:
    png512 = base64.b64encode(f.read()).decode()
with open('res/logo.svg', 'w', encoding='utf-8', newline='\n') as f:
    f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512">\n'
            '  <!-- Clodex : deux personnages qui se tiennent la main, dégradé Claude -> blanc,\n'
            '       logo ChatGPT (gauche) et Claude (droite) dans les têtes. Généré par tools/install_logo.py.\n'
            '       Logos Claude et OpenAI : marques de leurs propriétaires. -->\n'
            f'  <image href="data:image/png;base64,{png512}" width="512" height="512"/>\n</svg>\n')

def symbol_b64(figure):
    buf = io.BytesIO()
    figure.resize((96, 96), G['Image'].LANCZOS).save(buf, 'PNG', optimize=True)
    return base64.b64encode(buf.getvalue()).decode()

# Interface : thème clair = dégradé Claude -> encre ; thème sombre = variante 11.
fig_light = G['figures'](G['continuous'](G['CLAUDE'], G['INK']), None, head_cols=(G['CREAM'], G['CREAM']))
symbols = {'i-clodex': symbol_b64(fig), 'i-clodex-light': symbol_b64(fig_light)}
p = 'ui/index.html'
s = open(p, encoding='utf-8').read()
for sid, b64 in symbols.items():
    pat = r'(<symbol id="' + sid + r'" viewBox="0 0 96 96"><image href="data:image/png;base64,)[^"]+"'
    s, n = re.subn(pat, lambda m: m.group(1) + b64 + '"', s, count=1)
    if n == 0:  # premier passage : créer le symbole à côté de #i-clodex
        anchor = '      <symbol id="i-clodex" '
        s = s.replace(anchor, f'      <symbol id="{sid}" viewBox="0 0 96 96"><image href="data:image/png;base64,{b64}" width="96" height="96"/></symbol>\n' + anchor, 1)
mark = '<svg viewBox="0 0 96 96"><use href="#i-clodex"/></svg>'
s = s.replace(mark, '<svg class="mark-light" viewBox="0 0 96 96"><use href="#i-clodex-light"/></svg>'
                    '<svg class="mark-dark" viewBox="0 0 96 96"><use href="#i-clodex"/></svg>')
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('logo installé')
