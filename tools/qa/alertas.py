# Añade la columna "alerta" al CSV de Calidad (lee y reescribe /tmp/equipo/calidad-ajustes.csv).
import csv, sys
from collections import defaultdict
path = sys.argv[1]
rows = list(csv.DictReader(open(path, encoding='utf-8-sig')))
base = [r for r in rows if r['emocion'] == 'Segun genero' and r['variar_estilo'] == 'No']
by = defaultdict(dict)
for r in base: by[(r['pista'], r['ajuste'])][r['genero']] = r['valor_mas_comun']
same_all = {k for k, d in by.items() if len(d) >= 3 and len(set(d.values())) == 1 and not k[1].startswith('=')}
rand_base = {(r['genero'], r['pista'], r['ajuste']) for r in base if r['cambia_entre_variaciones'] == 'si' and not r['ajuste'].startswith('=') and r['ajuste'] != 'receta variacion'}
grp = defaultdict(dict)
for r in rows: grp[(r['genero'], r['emocion'], r['variar_estilo'], r['pista'])][r['ajuste']] = r['valor_mas_comun']
moods = defaultdict(set)
for r in rows:
    if r['variar_estilo'] == 'No': moods[(r['genero'], r['pista'], r['ajuste'])].add(r['valor_mas_comun'])
counts = defaultdict(int)
for r in rows:
    a = []
    k = (r['pista'], r['ajuste']); g = grp[(r['genero'], r['emocion'], r['variar_estilo'], r['pista'])]
    if k in same_all: a.append('igual en todos los generos')
    if (r['genero'], r['pista'], r['ajuste']) in rand_base: a.append('azar sin control')
    if r['pista'] == 'Synth' and r['ajuste'] == 'A: Rol' and g.get('Extra/Rol extra', '').lower() not in ('', 'como se genera', 'no'): a.append('pisado por Rol extra=' + g['Extra/Rol extra'] + ' (no suena)')
    if r['pista'] == 'Bajo' and r['ajuste'] in ('T: Seguir kick', 'Extra/Evitar el kick') and g.get('T: Seguir kick') == 'si' and g.get('Extra/Evitar el kick') == 'Sí': a.append('contradictorio: Seguir kick y Evitar el kick a la vez')
    if r['origen'].startswith('parte'): a.append('lo cambia la parte, no el genero')
    if r['emocion'] != 'Segun genero' and not r['ajuste'].startswith('=') and len(moods[(r['genero'], r['pista'], r['ajuste'])]) == 1 and r['ajuste'] not in ('tempo BPM', 'escala', 'receta variacion'): pass
    r['alerta'] = ' ; '.join(a)
    for x in a: counts[x.split(' (')[0].split('=')[0]] += 1
fields = list(rows[0].keys())
with open(path, 'w', encoding='utf-8-sig', newline='') as f:
    w = csv.DictWriter(f, fieldnames=fields); w.writeheader(); w.writerows(rows)
print(len(rows), 'filas'); [print(' ', k, v) for k, v in sorted(counts.items())]
