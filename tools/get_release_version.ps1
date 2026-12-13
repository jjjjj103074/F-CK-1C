<#
.SYNOPSIS
    由指定的 entry.lua 讀取並輸出 F-CK-1C 模組版本。

.DESCRIPTION
    確認檔案只有一個供 DCS 模組資料使用的 FCK1C_VERSION。

.EXAMPLE
    .\tools\get_release_version.ps1
#>

param(
    [string]$EntryPath = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent $scriptDir

# 定位模組入口檔案
if ([string]::IsNullOrWhiteSpace($EntryPath)) {
    $EntryPath = Join-Path $repoRoot 'entry.lua'
}

if (-not (Test-Path -LiteralPath $EntryPath -PathType Leaf)) {
    throw "entry.lua not found: $EntryPath"
}

# 取出唯一的模組版本宣告
$content = Get-Content -Raw -Encoding UTF8 -LiteralPath $EntryPath
$pattern = '(?m)^\s*local\s+FCK1C_VERSION\s*=\s*"([^"]+)"\s*$'
$matches = [regex]::Matches($content, $pattern)

if ($matches.Count -ne 1) {
    throw "Expected exactly one FCK1C_VERSION declaration in entry.lua, found $($matches.Count)."
}

# 驗證版本字串格式
$version = $matches[0].Groups[1].Value
if ($version -notmatch '^v\d+\.\d+\.\d+(-[A-Za-z0-9._-]+)?$') {
    throw "Invalid FCK1C_VERSION value: $version"
}

Write-Output $version
