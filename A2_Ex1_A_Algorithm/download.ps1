$ErrorActionPreference = 'Stop'
$folder = Join-Path $PSScriptRoot 'data'
New-Item -ItemType Directory -Path $folder -Force | Out-Null
# Small public OSM map extract. HTTPS uses the Windows certificate store.
$osmApi = 'https:' + [char]47 + [char]47 + 'api.openstreetmap.org/api/0.6/map?bbox=106.690,10.770,106.708,10.783'
Invoke-WebRequest -UseBasicParsing -Uri $osmApi -OutFile (Join-Path $folder 'osm_district1.xml') -TimeoutSec 60
python (Join-Path $PSScriptRoot 'prepare_data.py')
if ($LASTEXITCODE -ne 0) { throw 'OSM conversion failed' }