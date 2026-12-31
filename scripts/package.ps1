# Run scripts/run.cmd test first. Supply the original Qt Base tar.xz in build/release-input.
param([string]$OutputDirectory = 'build/release-4.1.0',
      [string]$BuildDirectory = 'build/desktop',
      [switch]$WithInstaller)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$qt = if ($env:QT_ROOT) { $env:QT_ROOT } else { 'D:\Tool\Qt\6.12.1\mingw_64' }
$gcc = if ($env:GCC_ROOT) { $env:GCC_ROOT } else { 'D:\Tool\GCC\mingw1510_64' }
$env:Path = "$qt\bin;$gcc\bin;$env:Path"
$source = Get-Item 'build/release-input/qtbase-everywhere-src-6.12.1.tar.xz'
if ((Get-FileHash $source.FullName).Hash -ne 'cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53') {
    throw 'Qt Base source checksum mismatch'
}
$stage = "build/stage-$([guid]::NewGuid())"
$folder = "$stage/Cloudscreen"
New-Item -ItemType Directory -Force -Path "$folder/licenses/Qt", $OutputDirectory | Out-Null
Copy-Item "$BuildDirectory/Cloudscreen.exe",LICENSE,README.md,THIRD_PARTY.md -Destination $folder
New-Item -ItemType Directory -Path "$folder/docs","$folder/resources" | Out-Null
Copy-Item docs/capture.png,docs/settings.png,docs/pins.png,docs/split.png -Destination "$folder/docs"
Copy-Item resources/C_Screen.svg -Destination "$folder/resources"
& "$qt/bin/windeployqt.exe" --release --no-translations --no-opengl-sw --no-system-d3d-compiler --skip-plugin-types generic,iconengines,imageformats,tls,networkinformation "$folder/Cloudscreen.exe"
if ($LASTEXITCODE) { throw 'Qt deployment failed' }
# Local image splitting supports JPEG alongside Qt's built-in PNG and BMP.
New-Item -ItemType Directory -Force -Path "$folder/imageformats" | Out-Null
Copy-Item "$qt/plugins/imageformats/qjpeg.dll" -Destination "$folder/imageformats"
Copy-Item "$gcc/licenses/gcc","$gcc/licenses/winpthreads" -Destination "$folder/licenses" -Recurse
Copy-Item "$qt/sbom/qtbase-6.12.1.spdx" "$folder/licenses/Qt"
tar.exe -xf $source.FullName -C "$folder/licenses/Qt" --strip-components 1 qtbase-everywhere-src-6.12.1/LICENSES
if ($LASTEXITCODE) { throw 'Qt license extraction failed' }
foreach ($file in 'licenses/Qt/LICENSES/LGPL-3.0-only.txt','licenses/Qt/LICENSES/GPL-3.0-only.txt','platforms/qwindows.dll','Qt6Widgets.dll','libstdc++-6.dll','libwinpthread-1.dll','libgcc_s_seh-1.dll') {
    if (!(Test-Path "$folder/$file")) { throw "Missing $file" }
}
$zip = Join-Path $OutputDirectory 'Cloudscreen-Windows-x64.zip'
Compress-Archive -Path $folder -DestinationPath $zip -Force
Get-FileHash -Path $zip,$source.FullName | ForEach-Object {
    "$($_.Hash.ToLowerInvariant())  $(Split-Path $_.Path -Leaf)"
} | Set-Content -Encoding ascii (Join-Path $OutputDirectory 'SHA256SUMS.txt')
if ($WithInstaller) {
    & "$PSScriptRoot/build-installer.ps1" -OutputDirectory $OutputDirectory
}
