"""Generate main/places.json.gz from QWeather China-City-List and modood pca-code.
Usage: python3 tools/build_places.py China-City-List-latest.csv pca-code.json
Only the compressed table is needed by the firmware build. See WEATHER-HOURLY.md.
"""
import csv,gzip,json,sys
from pathlib import Path

areas={}
for province in json.loads(Path(sys.argv[2]).read_text(encoding='utf8')):
    for city in province['children']:
        for district in city.get('children',[]):
            parent=city['name']
            if parent=='市辖区' or '直辖县级' in parent or len(parent)==1:
                parent=''
            areas[district['code']]=(district['name'],parent)
rows=[]
covered=set()
with open(sys.argv[1],encoding='utf-8-sig') as file:
    version=next(file).split(',')[0]
    for row in csv.DictReader(file):
        name,province,city,code=[row[k] for k in ('Location_Name_ZH','Adm1_Name_ZH','Adm2_Name_ZH','AD_code')]
        full=name
        if code in areas:
            # Preserve the weather service's aliases, including short autonomous county names.
            full,city=areas[code]
            covered.add(code)
        elif city==name+'市' or province==name+'市':
            full=name+'市'
        if city in (province,full,name):city=''
        lat,lon=[round(float(row[k])*100) for k in ('Latitude','Longitude')]
        assert -9000<=lat<=9000 and -18000<=lon<=18000
        rows.append([full,name if name!=full else '',province,city,row['Location_Name_EN'],lat,lon])
raw=json.dumps(rows,ensure_ascii=False,separators=(',',':')).encode()
result=gzip.compress(raw,compresslevel=9,mtime=0)
Path('main/places.json.gz').write_bytes(result)
cities={code for code,(name,_) in areas.items() if name.endswith('市')}
print(version,len(rows),'places,',len(cities&covered),'of',len(cities),'county city codes,',len(result),'bytes')
