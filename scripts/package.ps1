# Makes release\LevismLauncher-<version>-windows-x64.zip and -setup.exe from the builds (build-engine.bat, build.bat).
# -SourceUrl: where the source code of this version is. GPL-3.0 asks for it.
param([string]$SourceUrl = "https://github.com/liNoyn/LevismLauncher")
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot
$toolchain = Join-Path $root ".toolchain"
$cmakeLists = Get-Content "$root\launcher\CMakeLists.txt" -Raw
$version = (@("MAJOR", "MINOR", "PATCH") | ForEach-Object { [regex]::Match($cmakeLists, "set\(Launcher_VERSION_$_ (\d+)\)").Groups[1].Value }) -join "."
$release = Join-Path $root "release"
$name = "LevismLauncher-$version-windows-x64"
$stage = Join-Path $release "LevismLauncher"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }

& cmd.exe /c "`"$PSScriptRoot\install.bat`" `"$stage`"" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "install.bat failed" }

# The licences of what is linked into the two programs
$licenses = Join-Path $stage "licenses"
$env:GOPATH = "$toolchain\gopath"; $env:GOCACHE = "$toolchain\gocache"; $env:GOTOOLCHAIN = "local"; $env:CGO_ENABLED = "0"
Push-Location "$root\engine"
$modules = & "$toolchain\goroot\go\bin\go.exe" list -tags production -deps -f '{{with .Module}}{{if not .Main}}{{.Path}} {{.Version}}|{{.Dir}}{{end}}{{end}}' ./cmd/levi-engine | Where-Object { $_ } | Sort-Object -Unique
Pop-Location
if (-not $modules) { throw "no Go modules listed" }
function Add-License([string]$to, [string]$title, [string[]]$files) {
    $text = ($files | ForEach-Object { [IO.File]::ReadAllText($_) }) -join "`n`n"
    [IO.File]::AppendAllText($to, "==== $title ====`n`n$text`n`n")
}
Add-License "$licenses\engine-modules.txt" "Go" @("$toolchain\goroot\go\LICENSE")
foreach ($module in $modules) {
    $title, $dir = $module.Split("|")
    $files = Get-ChildItem $dir -File | Where-Object { $_.Name -match '^(licen[sc]e|copying|notice)' } | ForEach-Object FullName
    if (-not $files) { throw "$title has no licence file" }
    Add-License "$licenses\engine-modules.txt" $title $files
    if ($title -like "github.com/LiteLDev/lip/sdk/go *") { Copy-Item $files[0] "$licenses\LGPL-3.0 (Qt).txt" }
}
if (-not (Test-Path "$licenses\LGPL-3.0 (Qt).txt")) { throw "the text of the LGPL is missing" }
foreach ($port in Get-ChildItem "$toolchain\vcpkg_installed\x64-windows-static-md\share\*\copyright") {
    if ($port.Directory.Name -notmatch '^(vcpkg-|ECM)') { Add-License "$licenses\launcher-libraries.txt" $port.Directory.Name @($port.FullName) }
}
Copy-Item "$root\engine\native\levilauncher\LICENSES\nlohmann-json.MIT.txt" $licenses

$readme = @"
Levism Launcher $version

levismlauncher.exe starts the launcher. Keep all files of this folder together.
The program is not signed, so Windows may show "Windows protected your PC" the first time.

Instances, mods, worlds and accounts are those of LeviLauncher (%LOCALAPPDATA%\LeviLauncher).
Groups, icons and notes are in %APPDATA%\LevismLauncher.

A modified Prism Launcher on the engine of LeviLauncher, under GPL-3.0-only (licenses\).
It is not an official version of either, and not affiliated with Mojang or Microsoft.
"@
$readme += "`r`nSource code and bug reports: $SourceUrl`r`n"
[IO.File]::WriteAllText("$stage\README.txt", $readme)

foreach ($needed in "levismlauncher.exe", "levi-engine.exe", "vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "Qt6Core.dll", "levismlauncher_updater.exe", "platforms\qwindows.dll") {
    if (-not (Test-Path "$stage\$needed")) { throw "$needed is missing" }
}
# Some licences come from a read-only cache
Get-ChildItem $stage -Recurse -File | Where-Object IsReadOnly | ForEach-Object { $_.IsReadOnly = $false }

# What an update takes away and puts in
$files = @(Get-ChildItem $stage | ForEach-Object Name) + "manifest.txt"
[IO.File]::WriteAllText("$stage\manifest.txt", ($files -join "`n") + "`n")

# Nobody needs to know who built it
foreach ($file in Get-ChildItem $stage -Recurse -File) {
    $bytes = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($file.FullName))
    $wide = [Text.Encoding]::GetEncoding(28591).GetString([Text.Encoding]::Unicode.GetBytes("\Users\$env:USERNAME"))
    if ($bytes.IndexOf("\Users\$env:USERNAME", [StringComparison]::OrdinalIgnoreCase) -ge 0 -or $bytes.Contains($wide)) { throw "$($file.Name) contains the folder of the user" }
}

$zip = Join-Path $release "$name.zip"
if (Test-Path $zip) { Remove-Item $zip }
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $release "LevismLauncher"
if ($LASTEXITCODE -ne 0) { throw "tar failed" }
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
[IO.File]::WriteAllText("$zip.sha256", "$hash  $name.zip`n")
"$zip  $([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB"

$setup = Join-Path $release "$name-setup.exe"
if (Test-Path $setup) { Remove-Item $setup }
# The picture beside the first and the last page, for 200 %
Add-Type -AssemblyName System.Drawing
$side = Join-Path $release "side.bmp"
$picture = New-Object Drawing.Bitmap 328, 628, ([Drawing.Imaging.PixelFormat]::Format24bppRgb)
$canvas = [Drawing.Graphics]::FromImage($picture)
$canvas.InterpolationMode = "HighQualityBicubic"
$fill = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.Point 0, 0), (New-Object Drawing.Point 0, 628), ([Drawing.Color]::FromArgb(242, 246, 238)), ([Drawing.Color]::FromArgb(206, 224, 190))
$canvas.FillRectangle($fill, 0, 0, 328, 628)
$logo = [Drawing.Image]::FromFile("$root\docs\images\logo.png")
$canvas.DrawImage($logo, 64, 170, 200, 200)
$canvas.Dispose(); $logo.Dispose()
$picture.Save($side, [Drawing.Imaging.ImageFormat]::Bmp); $picture.Dispose()
& "$toolchain\nsis-3.13\makensis.exe" /V2 /WX "/DSIDE=$side" "/DVERSION=$version" "/DSTAGE=$stage" "/DICON=$root\launcher\program_info\levismlauncher.ico" "/DOUT=$setup" "$PSScriptRoot\installer.nsi"
Remove-Item $side
if ($LASTEXITCODE -ne 0) { throw "makensis failed" }
$hash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
[IO.File]::WriteAllText("$setup.sha256", "$hash  $name-setup.exe`n")
"$setup  $([math]::Round((Get-Item $setup).Length / 1MB, 1)) MB"
