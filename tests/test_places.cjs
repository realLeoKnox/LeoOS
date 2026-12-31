// Test the exact browser search without a web connection.
const fs=require('node:fs'),zlib=require('node:zlib'),assert=require('node:assert/strict'),vm=require('node:vm')
const page=fs.readFileSync(__dirname+'/../main/control.html','utf8')
const rows=JSON.parse(zlib.gunzipSync(fs.readFileSync(__dirname+'/../main/places.json.gz')))
const find=vm.runInNewContext(page.slice(page.indexOf('function normalizePlace'),page.indexOf('function showMatches'))+'; findPlaces')
const cases={'昆山':'昆山市','江苏省苏州市昆山市':'昆山市','浙江义乌':'义乌市','安陆市':'安陆市','江阴市':'江阴市','kunshan':'昆山市','林州市':'林州市','西安市长安区':'长安区','神木市':'神木市','云南省大理市':'大理市','中江县':'中江县','鄂尔多斯市':'鄂尔多斯市','长春市朝阳区':'朝阳区'}
for(const [q,expected] of Object.entries(cases)){
 const r=find(rows,q);assert.equal(r[0]?.name,expected,q)
}
for(const q of ['长安区','朝阳区','鼓楼区'])assert(new Set(find(rows,q).map(p=>p.admin1)).size>1,q)
console.log('PASS',rows.length,'locations, names, aliases, parent prefixes, pinyin and ambiguous districts')

for(const query of ['兴城','兴城市','葫芦岛市兴城市','辽宁省葫芦岛市兴城市','葫蘆島市興城市','興城','遼寧省葫蘆島市興城市','辽宁葫芦岛兴城','xingcheng','葫芦岛','葫芦岛市']){
 const hits=find(rows,query)
 const x=hits.find(p=>p.name==='兴城市'&&p.admin2==='葫芦岛市'&&p.admin1==='辽宁省')
 assert(x,query);assert.equal(x.latitude,40.62);assert.equal(x.longitude,120.73)
 if(!['葫芦岛','葫芦岛市'].includes(query))assert.equal(hits[0].name,'兴城市')
}
console.log('PASS Xingcheng full, abbreviated, traditional, pinyin and parent lookup')
