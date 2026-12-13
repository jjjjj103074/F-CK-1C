# 從配方指定的官方 NuGet 套件取得 SDK，回傳 SDK 與 UCRT 的根目錄
param([Parameter(Mandatory = $true)][hashtable]$Profile,
    [Parameter(Mandatory = $true)][string]$Directory)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'efm-build-common.ps1')

# 取得版本固定的 SDK 標頭、工具與 x64 函式庫
$version = $Profile.EfmWindowsSdkPackageVersion
$packages = [ordered]@{
    'microsoft.windows.sdk.cpp' = $Profile.EfmWindowsSdkCppSha256
    'microsoft.windows.sdk.cpp.x64' = $Profile.EfmWindowsSdkCppX64Sha256
}
foreach ($name in $packages.Keys) {
    $uri = "https://api.nuget.org/v3-flatcontainer/$name/$version/$name.$version.nupkg"
    $file = Join-Path $Directory "$name.$version.zip"
    Invoke-WebRequest -Uri $uri -OutFile $file -UseBasicParsing
    $actualHash = Get-EfmSha256 $file
    if ($actualHash -ne $packages[$name]) {
        throw "SDK 套件 $name 的 SHA-256 不符。預期：$($packages[$name])；實際：$actualHash。"
    }
    Expand-Archive -LiteralPath $file -DestinationPath (Join-Path $Directory $name) -Force
}

# 整理 C++ 專案預期的 x64 函式庫目錄
$sdk = Join-Path $Directory 'microsoft.windows.sdk.cpp\c'
$libraryPath = Join-Path $sdk "Lib\$($Profile.EfmWindowsSdkVersion)"
[IO.Directory]::CreateDirectory($libraryPath) | Out-Null
foreach ($kind in @('um', 'ucrt')) {
    Copy-Item -LiteralPath (Join-Path $Directory "microsoft.windows.sdk.cpp.x64\c\$kind") -Destination $libraryPath -Recurse -Force
}
Write-Host "已備妥 Windows SDK $version。"
Write-Output $sdk
