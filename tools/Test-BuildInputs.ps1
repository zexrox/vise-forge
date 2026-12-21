# Exercise the public build entry point with disposable inputs and no native data.
$ErrorActionPreference = 'Stop'
$parent = [IO.Path]::GetTempPath()
$tmp = Join-Path $parent ([guid]::NewGuid().ToString('N'))
$originalLocal = $env:LOCALAPPDATA
$originalPath = $env:PATH
try {
    $env:LOCALAPPDATA = Join-Path $tmp 'data'
    $env:PATH = Join-Path $tmp 'tools'
    $tools = [IO.Directory]::CreateDirectory($env:PATH).FullName
    $profiles = [IO.Directory]::CreateDirectory((Join-Path $tmp 'profiles')).FullName
    $cache = Join-Path $env:LOCALAPPDATA 'ViseForge/profiles'
    $build = Join-Path $tmp 'build'
    foreach ($name in 'Build.ps1','Check-BuildInputs.ps1','Prepare-Profiles.ps1','native-headers.json') {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $tools
    }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../profiles/schema.json') -Destination $profiles

    function Assert-ViseFailure([string[]]$Expected, [string]$Source = '', [switch]$CheckOnly) {
        $message = $null
        try { & "$tools/Build.ps1" -Source $Source -Build $build -CheckOnly:$CheckOnly }
        catch { $message = $_.Exception.Message }
        foreach ($part in $Expected) {
            if (!$message -or !$message.Contains($part)) { throw "Expected '$part' in '$message'" }
        }
        if ($message -match 'Expected ctest|Cannot run .*ctest') { throw "Valid CTest was rejected. $message" }
        if ((Test-Path -LiteralPath $build) -or (Test-Path -LiteralPath "$tools/configured")) {
            throw 'Preflight reached configure'
        }
    }

    $manifest = Get-Content -LiteralPath "$tools/native-headers.json" -Raw | ConvertFrom-Json
    $headers = @($manifest.headers.PSObject.Properties.Name)
    Assert-ViseFailure -Expected (@('Missing cmake','Missing ctest','Missing git','Missing python','Portable subset') + $headers) -CheckOnly

    # A tool version query is allowed. Record any other invocation.
    @'
@echo off
if "%1"=="--version" (
    echo cmake version 3.23.0
    exit /b 1
)
echo unexpected > "%~dp0configured"
exit /b 1
'@ | Set-Content -LiteralPath "$tools/cmake.cmd" -Encoding Ascii
    # Simulate a successful multi-line tool call after a previous nonzero exit.
    @('@echo off', 'echo ctest version 3.24.1', 'echo Additional build information', 'exit /b 0') |
        Set-Content -LiteralPath "$tools/ctest.cmd" -Encoding Ascii
    $header = Join-Path $tmp $headers[0]
    [IO.Directory]::CreateDirectory((Split-Path $header)) | Out-Null
    'synthetic' | Set-Content -LiteralPath $header -Encoding Ascii
    $bad = [IO.Directory]::CreateDirectory((Join-Path $tmp 'bad source')).FullName
    '{}' | Set-Content -LiteralPath "$bad/1.0.2.1.json" -Encoding Ascii
    $shared = [IO.Directory]::CreateDirectory((Join-Path $env:LOCALAPPDATA 'VehicleForge/GameData')).FullName
    '{"schema":2}' | Set-Content -LiteralPath "$shared/profiles-v1.json" -Encoding Ascii
    Assert-ViseFailure -Expected @('Unsupported Vehicle Forge resource schema', 'Wrong SHA-256')
    Assert-ViseFailure -Source 'bad source' -Expected @(
        'Expected cmake 3.24', 'Wrong SHA-256', (Get-FileHash -LiteralPath $header).Hash,
        $headers[1], 'Incompatible input', '1.0.2.1.json', 'Missing profile input', 'natives.1.0.2.1.json'
    )
    if (Test-Path -LiteralPath $cache) { throw 'A failed check created a profile cache' }
    [IO.Directory]::CreateDirectory((Split-Path $cache)) | Out-Null
    'keep' | Set-Content -LiteralPath $cache -Encoding Ascii
    Assert-ViseFailure -Source $bad -Expected @('file blocks the profile directory') -CheckOnly
    [IO.File]::Move($cache, (Join-Path $tmp 'blocked-cache'))
    [IO.Directory]::CreateDirectory($cache) | Out-Null
    'keep' | Set-Content -LiteralPath "$cache/schema.json" -Encoding Ascii
    Assert-ViseFailure -Source $bad -Expected @('Conflicting file','schema.json') -CheckOnly
    if ((Get-Content -LiteralPath "$cache/schema.json") -ne 'keep') { throw 'Cache changed' }
    [IO.File]::Move("$profiles/schema.json", "$tmp/schema.bak")
    '{"schema":1,"headers":{}}' | Set-Content -LiteralPath "$tools/native-headers.json" -Encoding Ascii
    Assert-ViseFailure -Source $bad -Expected @('five native header paths','schema.json','natives.1.0.2.1.json')
    Write-Output 'Build input checks passed'
} finally {
    $env:PATH = $originalPath
    $env:LOCALAPPDATA = $originalLocal
    if ((Split-Path $tmp -Parent) -eq $parent.TrimEnd('\') -and
        (Split-Path $tmp -Leaf) -match '^[0-9a-f]{32}$' -and (Test-Path -LiteralPath $tmp)) {
        Remove-Item -LiteralPath $tmp -Recurse -Force
    }
}
