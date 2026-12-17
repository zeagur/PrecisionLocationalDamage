# Run after building the release preset. Nothing is written to the game directory.
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$version = (Get-Content vcpkg.json -Raw | ConvertFrom-Json).'version-string'
$name = "PrecisionLocationalDamage-$version"
$stage = Join-Path (Get-Location) "build/stage/$([guid]::NewGuid())"
$dist = New-Item -Force -ItemType Directory -Path build/dist
ctest --preset release
if ($LASTEXITCODE) { throw 'Release tests failed' }
cmake "-DCMAKE_INSTALL_PREFIX=$($stage.Replace('\','/'))" -DCMAKE_INSTALL_LOCAL_ONLY=ON -P build/release/cmake_install.cmake
if ($LASTEXITCODE) { throw 'Staging failed' }
$plugin = 'SKSE/Plugins/PrecisionLocationalDamage.dll'
$files = @(Get-ChildItem $stage -Recurse -File | Where-Object { $_.Extension -eq '.dll' })
if ($files.Count -ne 1 -or $files[0].FullName -ne (Join-Path $stage $plugin)) { throw 'Unexpected plugin contents' }
$readme = Join-Path $stage 'docs/PLD/README.md'
(Get-Content -Raw $readme).Replace('](docs/', '](') | Set-Content -Encoding utf8 -NoNewline $readme
$zip = Join-Path $dist "$name.zip"
$framework = Join-Path $dist "$name-framework-only.zip"
Compress-Archive -Path "$stage/*" -DestinationPath $framework -Force
$esp = 'package/PrecisionLocationalDamage.esp'
if ((Get-FileHash $esp).Hash -ne '10213183502BE07306B7317327B93C9A8FF39DC73431864BA27F0C801DF7D189') {
    throw 'Review the six spell IDs and plugin dependencies before changing the baseline ESP.'
}
Copy-Item $esp $stage
$defaults = New-Item -ItemType Directory "$stage/SKSE/Plugins/PrecisionLocationalDamage"
Copy-Item 'package/SKSE/Plugins/PrecisionLocationalDamage/Baseline.yaml' $defaults.FullName
Compress-Archive -Path "$stage/*" -DestinationPath $zip -Force
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    $dll = @($archive.Entries | Where-Object { $_.FullName.Replace('\','/') -eq $plugin })
    if ($dll.Count -ne 1) { throw 'Plugin missing from archive' }
    foreach ($entry in 'PrecisionLocationalDamage.esp','SKSE/Plugins/PrecisionLocationalDamage/Baseline.yaml') {
        if (!$archive.GetEntry($entry)) { throw "Baseline missing $entry" }
    }
    $stream = $dll[0].Open()
    try { $hash = (Get-FileHash -Algorithm SHA256 -InputStream $stream).Hash }
    finally { $stream.Dispose() }
    if ($hash -ne (Get-FileHash "build/release/PrecisionLocationalDamage.dll").Hash) { throw 'Archive DLL mismatch' }
} finally { $archive.Dispose() }
Copy-Item build/release/PrecisionLocationalDamage.pdb (Join-Path $dist "$name.pdb") -Force
# Include only the reviewed project files. Never recursively archive a working tree.
$sourceFiles = @(
    'CMakeLists.txt','CMakePresets.json','vcpkg.json','LICENSE','README.md','CHANGELOG.md','.clang-format','.clang-tidy',
    'scripts/package.ps1','docs/Configuration.md','docs/Engineering.md',
    'src/Combat.cpp','src/Config.cpp','src/main.cpp','src/Menu.cpp','src/PCH.h','src/PrecisionAPI.h',
    'src/Rules.cpp','src/Rules.h','src/Runtime.h',
    'tests/AddressCheck.cpp','tests/Check.cpp','tests/MenuCheck.cpp','tests/MenuFixture.cpp','tests/PluginCheck.cpp','tests/Tests.cpp',
    'package/PrecisionLocationalDamage.esp','package/SKSE/Plugins/PrecisionLocationalDamage/Baseline.yaml'
)
$srcZip = Join-Path $dist "$name-source.zip"
$source = [IO.Compression.ZipArchive]::new([IO.File]::Create($srcZip), [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($path in $sourceFiles) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($source, (Resolve-Path -LiteralPath $path).Path, $path)
    }
} finally { $source.Dispose() }
Get-ChildItem $dist -File -Filter "$name*" | Where-Object Extension -in '.zip','.pdb' | ForEach-Object {
    "$((Get-FileHash $_.FullName).Hash)  $($_.Name)"
} | Set-Content (Join-Path $dist "$name.sha256") -Encoding ascii
Get-Content (Join-Path $dist "$name.sha256")
