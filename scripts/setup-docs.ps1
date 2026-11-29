param(
    [string]$LibraryRoot = 'D:\LIB'
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$libraryPath = [IO.Path]::GetFullPath($LibraryRoot)
$toolchainPath = Join-Path $libraryPath 'smoframework\docs-toolchain'
$cachePath = Join-Path $libraryPath 'smoframework\npm-cache'
$tempPath = Join-Path $libraryPath 'smoframework\tmp'
$docsPath = Join-Path $repoRoot 'docs'
$modulesPath = Join-Path $docsPath 'node_modules'

if (-not (Get-Command npm.cmd -ErrorAction SilentlyContinue)) {
    throw 'Node.js 22+ and npm must already be installed. No global tool will be installed by this script.'
}
if (Test-Path -LiteralPath $modulesPath) {
    $existing = Get-Item -LiteralPath $modulesPath -Force
    $expectedTarget = Join-Path $toolchainPath 'node_modules'
    if ($existing.LinkType -ne 'Junction' -or $existing.Target -notcontains $expectedTarget) {
        throw "An existing node_modules is not the expected D:\LIB junction. Inspect it before changing the dependency location: $modulesPath"
    }
}

New-Item -ItemType Directory -Force -Path $toolchainPath, $cachePath, $tempPath | Out-Null
Copy-Item -LiteralPath (Join-Path $docsPath 'package.json'), (Join-Path $docsPath 'package-lock.json') -Destination $toolchainPath
$previousCache = $env:npm_config_cache
$previousTemp = $env:TEMP
$previousTmp = $env:TMP
try {
    $env:npm_config_cache = $cachePath
    $env:TEMP = $tempPath
    $env:TMP = $tempPath
    & npm.cmd ci --prefix $toolchainPath --no-fund --no-audit
    if ($LASTEXITCODE -ne 0) { throw "npm ci failed ($LASTEXITCODE)" }
} finally {
    $env:npm_config_cache = $previousCache
    $env:TEMP = $previousTemp
    $env:TMP = $previousTmp
}

if (-not (Test-Path -LiteralPath $modulesPath)) {
    New-Item -ItemType Junction -Path $modulesPath -Target (Join-Path $toolchainPath 'node_modules') | Out-Null
}
Write-Output "Docs dependencies: $toolchainPath"
Write-Output "npm cache: $cachePath"
Write-Output 'Next: npm.cmd run dev --prefix docs'
