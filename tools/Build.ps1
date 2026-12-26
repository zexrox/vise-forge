param([string]$Source = "", [string]$Build = "build", [switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot)
try {
    & ./tools/Check-BuildInputs.ps1 -Source $Source
    if ($CheckOnly) { return }
    $profileDir = & ./tools/Prepare-Profiles.ps1 -Source $Source -Optional
    $hasProfiles = [bool]$profileDir
    if (!$profileDir) { $profileDir = Join-Path $env:LOCALAPPDATA 'ViseForge/profiles' }
    cmake -S . -B $Build -A x64 "-DVISE_PROFILE_INPUT:PATH=$profileDir" -DVISE_BUILD_CORE=ON -DVISE_BUILD_HOSTS=ON -DVISE_BUILD_ADAPTERS=ON -DVISE_BUILD_PLUGINS=ON -DBUILD_TESTING=ON -DVISE_ENABLE_IMGUI_OVERLAY=ON -DVISE_BUILD_MENU_PLUGIN=ON -DVISE_BUILD_MNK_PLUGIN=ON -DVISE_BUILD_VFS_PLUGIN=ON
    if ($LASTEXITCODE) {throw "CMake configure failed"}
    cmake --build $Build --config Release --parallel 4
    if ($LASTEXITCODE) {throw "Compilation failed"}
    if ($hasProfiles) {
        ctest --test-dir $Build -C Release --output-on-failure
    } else {
        Write-Warning 'Profile inputs absent. Running portable subset only.'
        ctest --test-dir $Build -C Release -E 'vise.core.reliability|vise.offline.core.(profiles|natives|native_abi_regression|code_locator)$' --output-on-failure
    }
    if ($LASTEXITCODE) {throw "CTest failed"}
} finally { Pop-Location }
