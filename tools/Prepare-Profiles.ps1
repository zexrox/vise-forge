param([string]$Source = "", [string]$RunnerRoot = "", [switch]$Optional, [switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$cache = Join-Path $env:LOCALAPPDATA 'ViseForge/profiles'
$forgeHome = Join-Path $env:LOCALAPPDATA 'VehicleForge'
$workspace = $forgeHome
$selection = Join-Path $forgeHome 'workspace-v1.json'
if (!$Source -and (Test-Path -LiteralPath $selection)) {
    $settings = Get-Content -LiteralPath $selection -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($settings.schema -ne 1 -or $settings.active -isnot [string] -or !$settings.locations) {
        throw 'Invalid Vehicle Forge workspace settings. Restore the workspace in Studio or select -Source.'
    }
    if ($settings.active) {
        $key = $settings.active
        $workspace = $settings.locations.PSObject.Properties[$key].Value
        if ($key -cnotmatch '^[0-9a-f]{32}$' -or $workspace -isnot [string] -or
            $workspace.Replace('\','/') -notmatch '^[a-zA-Z]:/' -or ($workspace.Replace('\','/') -split '/') -contains '..' -or
            $workspace -eq $forgeHome) {
            throw 'Invalid Vehicle Forge workspace path. Restore the workspace in Studio or select -Source.'
        }
        foreach ($folder in @($workspace, [IO.Path]::Combine($workspace, 'Projects'), [IO.Path]::Combine($workspace, "Builds/.vf-installed-$key"))) {
            try {
                $dir = Get-Item -LiteralPath $folder -ErrorAction Stop
                if (!$dir.PSIsContainer) { throw 'Expected a directory' }
                while ($dir) {
                    if ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Linked workspace directory' }
                    $dir = $dir.Parent
                }
            } catch {
                throw 'Vehicle Forge workspace unavailable. Reconnect its drive, restore the workspace in Studio or select -Source.'
            }
        }
    }
}
$shared = Join-Path $workspace 'GameData/profiles-v1.json'
if (!$Source -and (Test-Path -LiteralPath $shared)) {
    $data = Get-Content -LiteralPath $shared -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($data.schema -ne 1) {throw 'Unsupported Vehicle Forge resource schema'}
    if ($data.active) {
        $profile = $data.profiles.PSObject.Properties[$data.active].Value
        if (!$profile -or $profile.build -ne '1.0.2.1') {throw 'Invalid active resource profile'}
        $Source = $profile.vise
    }
}
if (!$Source) {
    if ($Optional -and !(Test-Path -LiteralPath $cache)) {return}
    $Source = $cache
}
if (![IO.Path]::IsPathRooted($Source)) {
    $Source = Join-Path $PWD.Path $Source
}
$profiles = $cache
if ($RunnerRoot) {
    $runner = Get-Item -LiteralPath $RunnerRoot
    if (!$runner.PSIsContainer -or ($runner.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        !(Test-Path -LiteralPath (Join-Path $runner.FullName 'vise_core.dll') -PathType Leaf)) {
        throw 'Select the isolated offline runner directory containing vise_core.dll'
    }
    $profiles = Join-Path $runner.FullName 'profiles'
}
$dir = [IO.DirectoryInfo]::new($profiles)
while ($dir) {
    if (Test-Path -LiteralPath $dir.FullName -PathType Leaf) {
        throw "A file blocks the profile directory at $($dir.FullName)"
    }
    if (($dir.Exists -and ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) -or
        (Test-Path -LiteralPath (Join-Path $dir.FullName '.git'))) {
        throw 'Do not store local profiles in a checkout or linked directory'
    }
    $dir = $dir.Parent
}
$hashes = @{
 '1.0.2.1.json' = 'C881E59533A9C485E1F3459D79F2EED6D903CB6B7AB73865C347AEE8146101CA'
 'natives.1.0.2.1.json' = 'FD1DE2D9742E298B86AFF0492CAF8DBC6498168B0C29307A128148E36FB4FCEF'
}
$problems = [Collections.Generic.List[string]]::new()
if (!$RunnerRoot) {
    $schema = Join-Path (Split-Path $PSScriptRoot) 'profiles/schema.json'
    try { $hashes['schema.json'] = (Get-FileHash -LiteralPath $schema -Algorithm SHA256).Hash }
    catch { $problems.Add("Cannot read $schema. $_") }
}
foreach ($name in $hashes.Keys) {
    $file = if ($name -eq 'schema.json') { $schema } else { Join-Path $Source $name }
    $dest = Join-Path $profiles $name
    try {
        if (!(Test-Path -LiteralPath $file -PathType Leaf)) {
            $problems.Add("Missing profile input $file")
        } else {
            $actual = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
            if ($actual -ne $hashes[$name]) {
                $problems.Add("Incompatible input $file. Expected SHA-256 $($hashes[$name]), got $actual.")
            }
        }
        if ($dest -ne $file -and (Test-Path -LiteralPath $dest) -and
            (Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ne $hashes[$name]) {
            $problems.Add("Conflicting file $dest")
        }
    } catch { $problems.Add("Cannot verify $name. $_") }
}
if ($problems.Count) { throw ($problems -join "`n- ") }
if ($CheckOnly) { return $profiles }
[IO.Directory]::CreateDirectory($profiles) | Out-Null
foreach ($name in $hashes.Keys) {
 $dest = Join-Path $profiles $name
 if (!(Test-Path -LiteralPath $dest)) {
     $file = if ($name -eq 'schema.json') { $schema } else { Join-Path $Source $name }
     $bytes = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $file).Path)
     $stream = [IO.MemoryStream]::new($bytes)
     try {
         if ((Get-FileHash -InputStream $stream).Hash -ne $hashes[$name]) {throw "Source changed during preparation"}
     } finally { $stream.Dispose() }
     $output = [IO.File]::Open($dest, 'CreateNew', 'Write', 'None')
     try { $output.Write($bytes,0,$bytes.Length) } finally { $output.Dispose() }
 }
}

Write-Output $profiles
