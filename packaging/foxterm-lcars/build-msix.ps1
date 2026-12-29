# Build a full-trust x64 MSIX for FOXTerm LCARS from the Windows zip.
#
# Runs on Windows (GitHub Actions windows-latest or a local Windows machine
# with the Windows SDK MakeAppx.exe available).
#
#   ./packaging/foxterm-lcars/build-msix.ps1 -Version 1.0.0 `
#       -Zip dist/foxterm-lcars-1.0.0-win64.zip
param(
  [Parameter(Mandatory=$true)][string]$Version,
  [string]$Zip = "",
  [string]$OutputDirectory = "dist",
  [string]$Identity = "",
  [string]$Publisher = "",
  [string]$PublisherDisplayName = "Martin Oberzalek"
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
  $OutputDirectory = "dist"
}
if (-not [System.IO.Path]::IsPathRooted($OutputDirectory)) {
  $OutputDirectory = Join-Path $RepoRoot $OutputDirectory
}

if ([string]::IsNullOrWhiteSpace($Identity)) {
  $Identity = $env:FOXTERM_MSIX_IDENTITY
}
if ([string]::IsNullOrWhiteSpace($Identity)) {
  $Identity = "MartinOberzalek.FOXTermLCARS"
}
if ([string]::IsNullOrWhiteSpace($Publisher)) {
  $Publisher = $env:FOXTERM_MSIX_PUBLISHER
}
if ([string]::IsNullOrWhiteSpace($Publisher)) {
  $Publisher = "CN=53CADE00-B6BD-4507-A608-B3AA3D3853D7"
}

function Convert-MsixVersion {
  param([string]$Value)
  if ($Value -notmatch '^(\d+)\.(\d+)\.(\d+)') {
    throw "Cannot derive a four-part MSIX version from '$Value'"
  }
  $parts = @([int]$Matches[1], [int]$Matches[2], [int]$Matches[3], 0)
  foreach ($part in $parts) {
    if ($part -lt 0 -or $part -gt 65535) {
      throw "MSIX version component out of range in '$Value'"
    }
  }
  # Windows package identity uses a non-zero major version. Development builds
  # from an untagged commit produce 0.0.0-g...; map those to 1.0.0.0.
  if ($parts[0] -eq 0) {
    $parts[0] = 1
  }
  return ($parts -join '.')
}

function Find-SdkTool {
  param([string]$Name)
  $command = Get-Command $Name -ErrorAction SilentlyContinue
  if ($command) {
    return $command.Source
  }
  $roots = @()
  if (${env:ProgramFiles(x86)}) {
    $roots += (Join-Path ${env:ProgramFiles(x86)} "Windows Kits\10\bin")
  }
  if ($env:ProgramFiles) {
    $roots += (Join-Path $env:ProgramFiles "Windows Kits\10\bin")
  }
  foreach ($root in $roots) {
    if (-not (Test-Path -LiteralPath $root)) { continue }
    $versions = Get-ChildItem -LiteralPath $root -Directory | Sort-Object Name -Descending
    foreach ($version in $versions) {
      $candidate = Join-Path $version.FullName "x64\$Name"
      if (Test-Path -LiteralPath $candidate) {
        return $candidate
      }
    }
  }
  throw "Windows SDK tool $Name was not found"
}

$msixVersion = Convert-MsixVersion $Version
$safeVersion = $Version -replace '[^A-Za-z0-9._-]', '_'
$outputFile = Join-Path $OutputDirectory "foxterm-lcars-$safeVersion-x64.msix"
$makeappx = Find-SdkTool "makeappx.exe"

if ([string]::IsNullOrWhiteSpace($Zip)) {
  $dist = Join-Path $RepoRoot "dist"
  $zips = @(Get-ChildItem -LiteralPath $dist -Filter "*win64.zip" -File -ErrorAction SilentlyContinue |
    Sort-Object LastWriteTime -Descending)
  if ($zips.Count -eq 0) {
    throw "No *win64.zip found in $dist; pass -Zip"
  }
  $Zip = $zips[0].FullName
}
$Zip = (Resolve-Path -LiteralPath $Zip).Path

$work = Join-Path ([System.IO.Path]::GetTempPath()) ("foxterm-msix-" + [guid]::NewGuid().ToString("N"))
$extract = Join-Path $work "extract"
$staging = Join-Path $work "staging"
$assets = Join-Path $staging "Assets"
$manifestTemplate = Join-Path $PSScriptRoot "msix\AppxManifest.xml.in"
$manifestSource = Join-Path $PSScriptRoot "msix\Assets"

try {
  New-Item -ItemType Directory -Path $extract -Force | Out-Null
  New-Item -ItemType Directory -Path $staging -Force | Out-Null
  New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null

  Expand-Archive -LiteralPath $Zip -DestinationPath $extract -Force
  $exe = Get-ChildItem -LiteralPath $extract -Filter "foxterm.exe" -File -Recurse |
    Select-Object -First 1
  if (-not $exe) {
    throw "foxterm.exe was not found in $Zip"
  }
  $appRoot = $exe.Directory.FullName
  Copy-Item -Path (Join-Path $appRoot "*") -Destination $staging -Recurse -Force
  New-Item -ItemType Directory -Path $assets -Force | Out-Null
  Copy-Item -Path (Join-Path $manifestSource "*") -Destination $assets -Recurse -Force

  $manifest = Get-Content -Raw -LiteralPath $manifestTemplate
  $manifest = $manifest.Replace("@FOXTERM_MSIX_IDENTITY@", $Identity)
  $manifest = $manifest.Replace("@FOXTERM_MSIX_PUBLISHER@", $Publisher)
  $manifest = $manifest.Replace("@FOXTERM_MSIX_PUBLISHER_DISPLAY_NAME@", $PublisherDisplayName)
  $manifest = $manifest.Replace("@FOXTERM_MSIX_VERSION@", $msixVersion)
  if ($manifest -match '@FOXTERM_MSIX_[A-Z_]+@') {
    throw "Unreplaced placeholder in AppxManifest.xml.in"
  }
  $utf8 = New-Object System.Text.UTF8Encoding($false)
  [System.IO.File]::WriteAllText((Join-Path $staging "AppxManifest.xml"), $manifest, $utf8)

  & $makeappx pack /d $staging /p $outputFile /o
  if ($LASTEXITCODE -ne 0) {
    throw "MakeAppx pack failed with exit code $LASTEXITCODE"
  }
  if (-not (Test-Path -LiteralPath $outputFile)) {
    throw "MakeAppx did not create $outputFile"
  }

  Add-Type -AssemblyName System.IO.Compression.FileSystem
  $archive = [System.IO.Compression.ZipFile]::OpenRead($outputFile)
  try {
    $entries = @($archive.Entries | ForEach-Object { $_.FullName -replace '\\', '/' })
    foreach ($required in @("AppxManifest.xml", "foxterm.exe", "Assets/Square150x150Logo.png")) {
      if ($entries -notcontains $required) {
        throw "MSIX is missing $required"
      }
    }
  }
  finally {
    $archive.Dispose()
  }

  $size = (Get-Item -LiteralPath $outputFile).Length
  Write-Host "MSIX created: $outputFile ($size bytes)"
  Write-Host "Identity: $Identity"
  Write-Host "Publisher: $Publisher"
  Write-Host "Version: $msixVersion"
}
finally {
  if (Test-Path -LiteralPath $work) {
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
  }
}
