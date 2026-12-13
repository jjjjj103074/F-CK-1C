# 依儲存庫配方安裝固定工具鏈，回傳 MSBuild 與 SDK 根目錄
param([string]$RepoRoot = '', [Parameter(Mandatory = $true)][string]$InstallPath)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'efm-build-common.ps1')
if (-not $RepoRoot) { $RepoRoot = Split-Path -Parent $PSScriptRoot }
$RepoRoot = (Resolve-Path -LiteralPath $RepoRoot).Path
$InstallPath = [IO.Path]::GetFullPath($InstallPath)
$config = (Resolve-Path -LiteralPath (Join-Path $RepoRoot '.vsconfig')).Path

# 下載並核對固定版安裝檔
$profile = Get-EfmBuildProfile -RepoRoot $RepoRoot -IncludeInstaller
$directory = Split-Path -Parent $InstallPath
[IO.Directory]::CreateDirectory($directory) | Out-Null
$bootstrapper = Join-Path $directory 'efm-vs_BuildTools.exe'
Invoke-WebRequest -Uri $profile.EfmBuildToolsInstallerUrl -OutFile $bootstrapper -UseBasicParsing
$actualHash = Get-EfmSha256 $bootstrapper
if ($actualHash -ne $profile.EfmBuildToolsInstallerSha256) {
    throw "Build Tools 安裝檔 SHA-256 不符。預期：$($profile.EfmBuildToolsInstallerSha256)；實際：$actualHash。"
}

# 準備與參考 DLL 一致的 SDK 修補版本
$sdkRoot = & (Join-Path $PSScriptRoot 'install_efm_ci_sdk.ps1') -Profile $profile -Directory $directory

# 安裝配方指定的元件
$arguments = @('--quiet', '--wait', '--norestart', '--nocache', '--installPath', ('"{0}"' -f $InstallPath),
    '--config', ('"{0}"' -f $config))
$startedAt = [DateTime]::UtcNow
try {
    $process = Start-Process -FilePath $bootstrapper -ArgumentList $arguments -Wait -PassThru -WindowStyle Hidden
    if ($process.ExitCode -notin @(0, 3010)) {
        throw "Build Tools 安裝失敗（結束碼 $($process.ExitCode)）。"
    }

    # 核對安裝路徑與工具版本
    $msbuild = Join-Path $InstallPath 'MSBuild\Current\Bin\MSBuild.exe'
    & (Join-Path $PSScriptRoot 'check_efm_toolchain.ps1') -RepoRoot $RepoRoot -MsBuildPath $msbuild -SdkRoot $sdkRoot | Out-Host
}
catch {
    # 保存失敗安裝或驗證的診斷紀錄
    $diagnostics = Join-Path $directory 'efm-buildtools-diagnostics'
    [IO.Directory]::CreateDirectory($diagnostics) | Out-Null
    Get-ChildItem -LiteralPath $env:TEMP -Filter 'dd_*.log' -File |
        Where-Object LastWriteTimeUtc -ge $startedAt |
        Copy-Item -Destination $diagnostics -ErrorAction Continue
    Write-Host "Build Tools 診斷目錄：$diagnostics"
    throw
}
[pscustomobject]@{ MsBuild = $msbuild; SdkRoot = $sdkRoot }
