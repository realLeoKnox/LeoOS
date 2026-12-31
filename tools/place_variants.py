"""Regenerate the UI traditional-character lookup from the bundled district names.
Optional development tool. Run from the repository root with ICU uconv on PATH.
"""
import gzip,json,subprocess
from pathlib import Path
rows=json.load(gzip.open('main/places.json.gz'))
chars=sorted(set(''.join(''.join(row[:4]) for row in rows)))
def convert(text,direction):
    return subprocess.check_output(['uconv','-x',direction],input=text,text=True)
traditional=convert('\n'.join(chars),'Hans-Hant').splitlines()
simplified=convert('\n'.join(traditional),'Hant-Hans').splitlines()
pairs=''.join(sorted(set(a+b for a,b in zip(traditional,simplified) if len(a)==len(b)==1 and a!=b)))
assert all(k in pairs for k in ['興兴','島岛','蘆芦','遼辽','寧宁'])
p=Path('main/control.html')
s=p.read_text()
a=s.index("const placeChars='")+len("const placeChars='")
p.write_text(s[:a]+pairs+s[s.index("';",a):])
