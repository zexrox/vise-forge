# Synthetic validation of discovery, precedence and path containment.
$ErrorActionPreference = 'Stop'
$tool = Join-Path $PSScriptRoot 'Prepare-Profiles.ps1'
$previous = $env:LOCALAPPDATA
$tmp = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
try {
    $env:LOCALAPPDATA = $tmp
    $dir = New-Item -ItemType Directory -Path (Join-Path $tmp 'VehicleForge/GameData') -Force
    if (& $tool -Optional) { throw 'Unexpected cache' }
    $path = Join-Path $dir.FullName 'profiles-v1.json'
    '{"schema":2}' | Set-Content -LiteralPath $path
    try { & $tool; throw 'Accepted wrong schema' }
    catch { if ($_.Exception.Message -notlike '*Unsupported Vehicle Forge resource schema*') { throw } }
    $bad = New-Item -ItemType Directory -Path (Join-Path $tmp 'bad')
    foreach ($file in '1.0.2.1.json','natives.1.0.2.1.json') {
        '{}' | Set-Content -LiteralPath (Join-Path $bad.FullName $file)
    }
    @{schema=1;active='sample';profiles=@{sample=@{build='1.0.2.1';vise=$bad.FullName}}} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $path
    try { & $tool; throw 'Accepted mismatched profile' }
    catch { if ($_.Exception.Message -notlike '*Incompatible input*') {throw} }
    # Current Vehicle Forge stores resource profiles inside its selected workspace.
    # A stale default index must never shadow the active selection.
    '{"schema":2}' | Set-Content -LiteralPath $path
    $key = '0123456789abcdef0123456789abcdef'
    $workspace = Join-Path $tmp 'other workspace'
    $selection = Join-Path $tmp 'VehicleForge/workspace-v1.json'
    @{schema=1;active=$key;locations=@{$key=$workspace}} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $selection -Encoding UTF8
    try { & $tool -CheckOnly; throw 'Accepted unavailable workspace' }
    catch { if ($_.Exception.Message -notlike '*workspace unavailable*') { throw } }
    try { & $tool -Source $bad.FullName -CheckOnly; throw 'Accepted mismatched explicit source' }
    catch { if ($_.Exception.Message -notlike '*Incompatible input*') { throw } }
    foreach ($folder in 'Projects',"Builds/.vf-installed-$key",'GameData') {
        [IO.Directory]::CreateDirectory((Join-Path $workspace $folder)) | Out-Null
    }
    @{schema=1;active='sample';profiles=@{sample=@{build='1.0.2.1';vise=$bad.FullName}}} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $workspace 'GameData/profiles-v1.json') -Encoding UTF8
    try { & $tool -Optional -CheckOnly; throw 'Accepted mismatched workspace profile' }
    catch { if ($_.Exception.Message -notlike '*Incompatible input*') { throw } }
    if (Test-Path -LiteralPath (Join-Path $tmp 'ViseForge/profiles')) { throw 'Partial cache' }
    New-Item -ItemType Directory -Path (Join-Path $tmp '.git') | Out-Null
    try { & $tool -Source $bad.FullName; throw 'Accepted checkout' }
    catch { if ($_.Exception.Message -notlike '*checkout*linked directory*') { throw } }
    Write-Output 'Profile guards passed'
} finally {
    $env:LOCALAPPDATA = $previous
    if ((Split-Path $tmp -Parent) -eq [IO.Path]::GetTempPath().TrimEnd('\') -and
        (Split-Path $tmp -Leaf) -match '^[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $tmp -Force -Recurse
    }
}
