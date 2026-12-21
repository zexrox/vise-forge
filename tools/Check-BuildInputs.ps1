# Check the Windows build tools and inputs without configuring or populating the cache.
param([string]$Source = "")
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$problems = [Collections.Generic.List[string]]::new()

foreach ($tool in 'cmake', 'ctest') {
    $command = Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$command) {
        $problems.Add("Missing $tool on PATH. Install CMake 3.24 or later and reopen the terminal.")
        continue
    }
    try {
        # Drain all output before checking the process exit code.
        $version = @(& $command.Source --version)[0]
        if ($LASTEXITCODE -ne 0 -or $version -notmatch "^$tool version (\d+\.\d+)" -or
            [version]$Matches[1] -lt [version]'3.24') {
            $problems.Add("Expected $tool 3.24 or later at $($command.Source). Found '$version'.")
        }
    } catch { $problems.Add("Cannot run $($command.Source) --version. $_") }
}

function Test-ViseCompiler {
    if ($env:VCToolsInstallDir -and (Test-Path -LiteralPath (Join-Path $env:VCToolsInstallDir 'bin/Hostx64/x64/cl.exe') -PathType Leaf)) {
        return $true
    }
    $locator = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $locator -PathType Leaf) {
        $installations = & $locator -products '*' -prerelease -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        foreach ($vs in $installations) {
            $tools = Join-Path $vs 'VC/Tools/MSVC'
            foreach ($dir in Get-ChildItem -LiteralPath $tools -Directory -ErrorAction SilentlyContinue) {
                if (Test-Path -LiteralPath (Join-Path $dir.FullName 'bin/Hostx64/x64/cl.exe') -PathType Leaf) { return $true }
            }
        }
    }
    return $false
}

function Test-ViseWindowsSdk {
    $kits = Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' -ErrorAction SilentlyContinue
    foreach ($sdk in @($env:WindowsSdkDir, $kits.KitsRoot10)) {
        if (!$sdk) { continue }
        foreach ($include in Get-ChildItem -LiteralPath (Join-Path $sdk 'Include') -Directory -ErrorAction SilentlyContinue) {
            $lib = Join-Path $sdk "Lib/$($include.Name)"
            if ((Test-Path -LiteralPath (Join-Path $include.FullName 'um/Windows.h') -PathType Leaf) -and
                (Test-Path -LiteralPath (Join-Path $lib 'um/x64/kernel32.lib') -PathType Leaf) -and
                (Test-Path -LiteralPath (Join-Path $lib 'ucrt/x64/ucrt.lib') -PathType Leaf)) { return $true }
        }
    }
    return $false
}

if (!(Test-ViseCompiler)) { $problems.Add('Install the Visual Studio C++ x64 build tools with C++20 support.') }
if (!(Test-ViseWindowsSdk)) { $problems.Add('Install a Windows 10 or 11 SDK with x64 headers and libraries.') }

$beforeHeaders = $problems.Count
$manifest = Join-Path $PSScriptRoot 'native-headers.json'
try {
    $data = Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json
    $names = @($data.headers.PSObject.Properties.Name)
    if ($data.schema -ne 1 -or $names.Count -ne 5 -or ($names | Where-Object { $_ -notmatch '^(sdk/include|plugins/vise-menu/src)/[a-z_]+\.hpp$' })) {
        throw 'Expected the five native header paths from the source distribution'
    }
    foreach ($item in $data.headers.PSObject.Properties) {
        $path = Join-Path $root $item.Name
        try {
            if ($item.Value -notmatch '^[a-f0-9]{64}$') { throw 'Invalid SHA-256 in manifest' }
            if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
                $problems.Add("Missing header $($item.Name)")
                continue
            }
            # Match the linked-destination guard in Prepare-NativeHeaders.py.
            $part = $root
            foreach ($component in $item.Name.Split('/')) {
                $part = Join-Path $part $component
                if ((Get-Item -LiteralPath $part -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
                    throw "Linked header destination $part"
                }
            }
            $actual = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
            if ($actual -ne $item.Value) {
                $problems.Add("Wrong SHA-256 for $($item.Name). Expected $($item.Value), got $actual.")
            }
        } catch { $problems.Add("Cannot read $path. $_") }
    }
} catch { $problems.Add("Cannot load $manifest. $_") }
if ($problems.Count -ne $beforeHeaders) {
    foreach ($helper in 'git','python') {
        if (!(Get-Command $helper -CommandType Application -ErrorAction SilentlyContinue)) {
            $problems.Add("Missing $helper on PATH for header preparation.")
        }
    }
    $problems.Add('Both build modes require all five headers. With Git and Python 3.12, run python tools/Prepare-NativeHeaders.py <authorized-checkout>. See docs/EXTERNAL_NATIVE_INPUTS.md.')
}

try {
    $cache = & "$PSScriptRoot/Prepare-Profiles.ps1" -Source $Source -Optional -CheckOnly
    if ($cache) {
        $mode = "Full offline suite. Verified profile inputs for $cache."
    } else {
        $mode = 'Portable subset. No profiles configured. For the full suite supply -Source <profile-directory> or run python tools/import_profiles.py <authorized-checkout>.'
    }
} catch {
    $mode = 'Configured profiles are invalid. Check -Source, the active Vehicle Forge profile and the Vise Forge cache.'
    $problems.Add($_.Exception.Message)
}
if ($problems.Count) {
    throw ("Build prerequisites failed before configuration.`n$mode`n- " + ($problems -join "`n- "))
}
Write-Host "Build prerequisites verified. $mode"
