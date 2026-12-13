<#
.SYNOPSIS
    以專案指定的工具版本建置 Release/x64 EFM DLL 並發布至模組的 bin 目錄。
#>
param([string]$MsBuildPath = '')

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'efm-build-common.ps1')
$repoRoot = Split-Path -Parent $PSScriptRoot

# 建置執行用 DLL
$result = Invoke-EfmNativeBuild -RepoRoot $repoRoot -Target Dll -MsBuildPath $MsBuildPath

# 發布到模組目錄
$destination = Join-Path $repoRoot 'bin\F-CK-1C_EFM.dll'
[IO.Directory]::CreateDirectory((Split-Path -Parent $destination)) | Out-Null
Copy-Item -LiteralPath $result.Output -Destination $destination -Force

# 核對建置與發布檔案的雜湊
$sourceHash = Get-EfmSha256 $result.Output
$runtimeHash = Get-EfmSha256 $destination
if ($sourceHash -ne $runtimeHash) { throw 'DLL 複製後雜湊不同，請重新建置。' }
Write-Output "DLL 已更新：$destination"
Write-Output "SHA256：$runtimeHash"
