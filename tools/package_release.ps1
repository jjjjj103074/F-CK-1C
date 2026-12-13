<#
.SYNOPSIS
    依指定版本建立 F-CK-1C 發行壓縮檔及 SHA256 檔案。

.DESCRIPTION
    將模組執行檔案與使用文件複製到 dist/F-CK-1C。
    壓縮檔名稱為 dist/F-CK-1C-<Version>.zip，附帶同名的 SHA256 檔案。

.EXAMPLE
    .\tools\package_release.ps1 -Version v0.1.0

.EXAMPLE
    .\tools\package_release.ps1 -Version v0.1.0-test -AllowDirty
#>

param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^[A-Za-z0-9._-]+$')]
    [string]$Version,

    [switch]$AllowDirty
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$ModuleName = 'F-CK-1C'
$DistDirName = 'dist'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent $scriptDir
$repoRootFull = [System.IO.Path]::GetFullPath($repoRoot)
$distRoot = Join-Path $repoRootFull $DistDirName
$packageRoot = Join-Path $distRoot $ModuleName
$zipPath = Join-Path $distRoot "$ModuleName-$Version.zip"
$hashPath = "$zipPath.sha256"

# 模組發行檔案清單
$requiredFiles = @(
    'entry.lua',
    'F-CK-1C.lua',
    'comm.lua',
    'Views.lua',
    'install.bat',
    'uninstall.bat',
    'LICENSE',
    'README.md',
    'README.zh-TW.md'
)

$optionalFiles = @(
    'F-CK-1C.png'
)

$requiredRuntimeFiles = @(
    'bin\F-CK-1C_EFM.dll'
)

$requiredDirs = @(
    'bin',
    'Cockpit',
    'FM',
    'Input',
    'Liveries',
    'Shapes',
    'Sounds',
    'Textures'
)

$optionalDirs = @(
    'Missions',
    'Options'
)

# 發行套件禁止項目
$forbiddenRootEntries = @(
    '.git',
    '.github',
    '.vscode',
    'docs',
    'node_modules',
    'src',
    'tools'
)

$forbiddenFilePattern = '\.(cpp|h|hpp|sln|vcxproj|filters|user|obj|pdb|ipdb|iobj|pch|exp|lib|ilk|tlog|lastbuildstate|ps1)$|^package(-lock)?\.json$'

# 驗證指定路徑的正規化絕對路徑位於指定根目錄下
function Assert-UnderRoot {
    param(
        [string]$Path,
        [string]$Root
    )

    $fullPath = [System.IO.Path]::GetFullPath($Path)
    $fullRoot = [System.IO.Path]::GetFullPath($Root)
    $rootPrefix = $fullRoot.TrimEnd('\') + '\'

    if (-not $fullPath.StartsWith($rootPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to modify path outside repository: $fullPath"
    }
}

# 驗證指定路徑位於儲存庫內後移除既有檔案或目錄
function Remove-ExistingPath {
    param(
        [string]$Path
    )

    if (-not (Test-Path -LiteralPath $Path)) { return }
    Assert-UnderRoot -Path $Path -Root $repoRootFull
    Remove-Item -LiteralPath $Path -Recurse -Force
}

# 檢查 Git 工作區是否乾淨，允許測試打包時可略過
function Assert-GitWorkingTreeClean {
    if ($AllowDirty) { return }

    try {
        $gitStatus = & git -C $repoRootFull status --porcelain --untracked-files=all
        $gitExitCode = $LASTEXITCODE
    }
    catch {
        throw "Unable to check git working tree status: $($_.Exception.Message)"
    }

    if ($gitExitCode -ne 0) {
        throw "Unable to check git working tree status. Git exited with code $gitExitCode."
    }

    if ($gitStatus) {
        $details = ($gitStatus | ForEach-Object { $_ }) -join "`n"
        throw "Working tree has uncommitted changes. Commit or stash them before release packaging, or rerun with -AllowDirty for a local test package.`n$details"
    }
}

# 檢查打包前必須存在的模組執行檔案
function Assert-RequiredRuntimeFiles {
    foreach ($file in $requiredRuntimeFiles) {
        $path = Join-Path $repoRootFull $file
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Missing required runtime file: $file"
        }
    }
}

# 將指定相對路徑的必要檔案複製至發行目錄，缺檔時回報錯誤
function Copy-RequiredFile {
    param(
        [string]$RelativePath
    )

    $source = Join-Path $repoRootFull $RelativePath
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) {
        throw "Missing required file: $RelativePath"
    }

    $destination = Join-Path $packageRoot $RelativePath
    New-Item -Path (Split-Path -Parent $destination) -ItemType Directory -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}

# 在指定的相對路徑存在檔案時複製至發行目錄
function Copy-OptionalFile {
    param(
        [string]$RelativePath
    )

    $source = Join-Path $repoRootFull $RelativePath
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { return }
    $destination = Join-Path $packageRoot $RelativePath
    New-Item -Path (Split-Path -Parent $destination) -ItemType Directory -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}

# 將指定相對路徑的必要目錄及內容複製至發行目錄，缺少時回報錯誤
function Copy-RequiredDirectory {
    param(
        [string]$RelativePath
    )

    $source = Join-Path $repoRootFull $RelativePath
    if (-not (Test-Path -LiteralPath $source -PathType Container)) {
        throw "Missing required directory: $RelativePath"
    }

    $destination = Join-Path $packageRoot $RelativePath
    New-Item -Path (Split-Path -Parent $destination) -ItemType Directory -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Recurse -Force
}

# 在指定的相對路徑存在目錄時複製其內容至發行目錄
function Copy-OptionalDirectory {
    param(
        [string]$RelativePath
    )

    $source = Join-Path $repoRootFull $RelativePath
    if (-not (Test-Path -LiteralPath $source -PathType Container)) { return }
    $destination = Join-Path $packageRoot $RelativePath
    New-Item -Path (Split-Path -Parent $destination) -ItemType Directory -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Recurse -Force
}

# 檢查發行目錄有無禁止打包的目錄或開發檔案
function Assert-CleanPackage {
    foreach ($entry in $forbiddenRootEntries) {
        $path = Join-Path $packageRoot $entry
        if (Test-Path -LiteralPath $path) {
            throw "Forbidden release package entry found: $entry"
        }
    }

    # 搜尋禁止發布的開發檔案
    $forbiddenFiles = Get-ChildItem -LiteralPath $packageRoot -Recurse -File |
        Where-Object { $_.Name -match $forbiddenFilePattern }
    if ($forbiddenFiles) {
        $names = ($forbiddenFiles | ForEach-Object { $_.FullName.Replace($packageRoot, $ModuleName) }) -join "`n"
        throw "Forbidden development file(s) found in package:`n$names"
    }
}

# 驗證發行目錄的材質目錄只包含 ZIP 檔案
function Assert-TexturesAreArchived {
    $textureRoot = Join-Path $packageRoot 'Textures'
    $looseTextures = Get-ChildItem -LiteralPath $textureRoot -Recurse -File |
        Where-Object { $_.Extension -ne '.zip' }
    if ($looseTextures) {
        $names = ($looseTextures | ForEach-Object { $_.FullName.Replace($packageRoot, $ModuleName) }) -join "`n"
        throw "Textures must stay inside zip archives. Loose file(s):`n$names"
    }
}

# 將發行壓縮檔的 SHA256 及檔名寫入對應的驗證檔
function Write-Sha256File {
    $hash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash
    $zipName = Split-Path -Leaf $zipPath
    Set-Content -Path $hashPath -Value "$hash *$zipName" -Encoding ASCII
}

# 驗證來源狀態與必要檔案
Assert-GitWorkingTreeClean
Assert-RequiredRuntimeFiles

# 清理先前打包的產物
New-Item -Path $distRoot -ItemType Directory -Force | Out-Null
Remove-ExistingPath -Path $packageRoot
Remove-ExistingPath -Path $zipPath
Remove-ExistingPath -Path $hashPath
New-Item -Path $packageRoot -ItemType Directory -Force | Out-Null

# 依發行清單複製檔案與目錄
foreach ($file in $requiredFiles) { Copy-RequiredFile -RelativePath $file }
foreach ($file in $optionalFiles) { Copy-OptionalFile -RelativePath $file }
foreach ($dir in $requiredDirs) { Copy-RequiredDirectory -RelativePath $dir }
foreach ($dir in $optionalDirs) { Copy-OptionalDirectory -RelativePath $dir }

# 檢查打包範圍與材質檔案
Assert-CleanPackage
Assert-TexturesAreArchived

# 輸出發行壓縮檔與驗證雜湊
Compress-Archive -Path $packageRoot -DestinationPath $zipPath -CompressionLevel Optimal
Write-Sha256File

Write-Output "Release package created:"
Write-Output "  $zipPath"
Write-Output "  $hashPath"
