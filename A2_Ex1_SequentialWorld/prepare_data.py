import hashlib
import json
import xml.etree.ElementTree as ET
from datetime import datetime, timezone
from pathlib import Path

folder = Path(__file__).parent/'data'
path = folder/'osm_district1.xml'
root = ET.parse(path).getroot()
elements = []
for e in root:
    if e.tag == 'node':
        elements.append(dict(type='node',id=int(e.attrib['id']),lat=float(e.attrib['lat']),lon=float(e.attrib['lon'])))
    elif e.tag == 'way':
        tags = {t.attrib['k']:t.attrib['v'] for t in e.findall('tag')}
        if 'highway' in tags:
            elements.append(dict(type='way',id=int(e.attrib['id']),nodes=[int(n.attrib['ref']) for n in e.findall('nd')],tags=tags))
out = folder/'osm_district1.json'
out.write_text(json.dumps(dict(elements=elements),ensure_ascii=False),encoding='utf-8')
meta = dict(source_url='https://api.openstreetmap.org/api/0.6/map?bbox=106.690,10.770,106.708,10.783',
            converted_utc=datetime.now(timezone.utc).isoformat(),osm_base=root.attrib,
            attribution='Map data (c) OpenStreetMap contributors',license='ODbL 1.0',
            copyright_url='https://www.openstreetmap.org/copyright',
            xml_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
            json_sha256=hashlib.sha256(out.read_bytes()).hexdigest(),elements=len(elements))
(folder/'provenance.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(meta,indent=2))