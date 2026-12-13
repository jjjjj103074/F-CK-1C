# 檢查指定或自動選擇的 MSBuild、MSVC 與 Windows SDK 是否符合建置配方
param([string]$ToolchainRoot = '', [string]$SdkRoot = '', [string]$RepoRoot = '', [string]$MsBuildPath = '')

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'efm-build-common.ps1')
if (-not $RepoRoot) { $RepoRoot = Split-Path -Parent $PSScriptRoot }

# 驗證指定工具鏈或搜尋已安裝的工具鏈
if ($ToolchainRoot) {
    $profile = Get-EfmBuildProfile $RepoRoot
    Assert-EfmToolchain -Profile $profile -ToolchainRoot $ToolchainRoot -SdkRoot $SdkRoot -MsBuildPath $MsBuildPath
}
else {
    $selected = Find-EfmBuildTools -RepoRoot $RepoRoot -MsBuildPath $MsBuildPath -SdkRoot $SdkRoot
    $profile = $selected.Profile
}
Write-Output "工具版本符合配方：MSBuild $($profile.EfmMsBuildVersion)；MSVC $($profile.EfmCompilerVersion)；SDK $($profile.EfmWindowsSdkVersion)。"
