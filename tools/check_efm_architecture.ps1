# 掃描指定 EFM 模組的 C++ 路徑、檔案行數及依賴邊界，彙整違規項目
param(
    [string]$ModuleRoot = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

# 自有 C++ 來源的行數上限
$maximumSourceLines = 700
$sourceExtensions = @('.cpp', '.h', '.hpp')
$findings = [System.Collections.Generic.List[string]]::new()

# 將根目錄內的絕對來源路徑轉為模組相對路徑
function Get-RelativeSourcePath {
    param(
        [string]$Root,
        [string]$Path
    )

    return $Path.Substring($Root.Length + 1)
}

# 由來源檔所在目錄及模組根目錄解析 include，回傳找到的完整檔案路徑
function Resolve-LocalInclude {
    param(
        [IO.FileInfo]$Source,
        [string]$Include,
        [string]$Root
    )

    $candidates = @(
        (Join-Path $Source.DirectoryName $Include),
        (Join-Path $Root $Include)
    )
    foreach ($candidate in $candidates) {
        $fullPath = [IO.Path]::GetFullPath($candidate)
        if (Test-Path -LiteralPath $fullPath -PathType Leaf) {
            return $fullPath
        }
    }
    return $null
}

# 以規則名稱、來源及目標路徑記錄一筆依賴違規
function Add-DependencyFinding {
    param(
        [string]$Source,
        [string]$Target,
        [string]$Rule
    )

    $findings.Add("$Rule`: $Source -> $Target")
}

# 檢查橋接層的核心依賴是否限於入口、契約與錯誤型別
function Test-DcsBridgeDependency {
    param(
        [string]$Source,
        [string]$Target
    )

    if ($Source -notlike 'DcsBridge\*' -or
        $Target -notlike 'Core\*') {
        return
    }
    if ($Target -eq 'Core\Fck1cEfm.h' -or
        $Target -eq 'Core\Diagnostics\ExecutionError.h' -or
        $Target -like 'Core\Contracts\*') {
        return
    }
    Add-DependencyFinding $Source $Target 'DcsBridge boundary violation'
}

# 回報指定系統跨用其他系統、橋接層或模擬層的依賴
function Test-ConcreteSystemDependency {
    param(
        [string]$Source,
        [string]$Target
    )

    if ($Source -notmatch '^Core\\Systems\\([^\\]+)\\') {
        return
    }
    $sourceOwner = $Matches[1]
    if ($Target -match '^Core\\Systems\\([^\\]+)\\' -and
        $Matches[1] -ne $sourceOwner) {
        Add-DependencyFinding $Source $Target 'Cross-System dependency'
    }
    if ($Target -like 'DcsBridge\*' -or
        $Target -like 'Core\Simulation\*') {
        Add-DependencyFinding $Source $Target 'System boundary violation'
    }
}

# 回報指定模型依賴系統層或其他模擬模型的情況
function Test-SimulationModelDependency {
    param(
        [string]$Source,
        [string]$Target
    )

    if ($Source -notmatch '^Core\\Simulation\\Models\\([^\\]+)\\') {
        return
    }
    $sourceOwner = $Matches[1]
    if ($Target -like 'Core\Systems\*') {
        Add-DependencyFinding $Source $Target `
            'Simulation Model boundary violation'
    }
    if ($Target -match '^Core\\Simulation\\Models\\([^\\]+)\\' -and
        $Matches[1] -ne $sourceOwner) {
        Add-DependencyFinding $Source $Target `
            'Cross-Simulation-Model dependency'
    }
}

# 回報共用層對橋接層、模擬層或系統層的依賴
function Test-CommonDependency {
    param(
        [string]$Source,
        [string]$Target
    )

    if ($Source -like 'Common\*' -and
        ($Target -like 'Core\Systems\*' -or
         $Target -like 'Core\Simulation\*' -or
         $Target -like 'DcsBridge\*')) {
        Add-DependencyFinding $Source $Target 'Common boundary violation'
    }
}

# 回報核心入口直接使用具體系統或模擬模型的依賴
function Test-CoreFacadeDependency {
    param(
        [string]$Source,
        [string]$Target
    )

    if ($Source -match '^Core\\Fck1cEfm\.(cpp|h)$' -and
        ($Target -match '^Core\\Systems\\[^\\]+\\' -or
         $Target -like 'Core\Simulation\Models\*')) {
        Add-DependencyFinding $Source $Target 'Core facade boundary violation'
    }
}

# 依來源及目標的模組相對路徑套用所有依賴規則
function Test-Dependency {
    param(
        [string]$Source,
        [string]$Target
    )

    Test-DcsBridgeDependency $Source $Target
    Test-ConcreteSystemDependency $Source $Target
    Test-SimulationModelDependency $Source $Target
    Test-CommonDependency $Source $Target
    Test-CoreFacadeDependency $Source $Target
}

# 掃描指定來源檔並將可解析至模組內的 include 交給依賴檢查
function Test-Includes {
    param(
        [IO.FileInfo[]]$Sources,
        [string]$Root
    )

    foreach ($source in $Sources) {
        $sourcePath = Get-RelativeSourcePath $Root $source.FullName
        foreach ($line in Get-Content -LiteralPath $source.FullName) {
            if ($line -notmatch '^\s*#\s*include\s*["<]([^">]+)[">]') {
                continue
            }

            # 定位模組內的依賴目標
            $target = Resolve-LocalInclude $source $Matches[1] $Root
            if ($null -eq $target -or
                -not $target.StartsWith(
                    $Root + [IO.Path]::DirectorySeparatorChar,
                    [StringComparison]::OrdinalIgnoreCase)) {
                continue
            }

            # 以模組相對路徑確認分層
            $targetPath = Get-RelativeSourcePath $Root $target
            Test-Dependency $sourcePath $targetPath
        }
    }
}

# 檢查核心根目錄只放置核心入口的 C++ 來源
function Test-CoreRoot {
    param([string]$Root)

    $coreRoot = Join-Path $Root 'Core'
    $allowed = @('Fck1cEfm.cpp', 'Fck1cEfm.h')
    foreach ($file in Get-ChildItem -LiteralPath $coreRoot -File) {
        if ($sourceExtensions -contains $file.Extension -and
            $allowed -notcontains $file.Name) {
            $findings.Add("Core root source is not an entry facade: $($file.Name)")
        }
    }
}

# 回報禁止使用的 Data 與 Systems 根目錄中的檔案
function Test-LegacyPaths {
    param([string]$Root)

    foreach ($relativePath in @('Data', 'Systems')) {
        $legacyRoot = Join-Path $Root $relativePath
        if (-not (Test-Path -LiteralPath $legacyRoot -PathType Container)) {
            continue
        }
        foreach ($file in Get-ChildItem -LiteralPath $legacyRoot -File -Recurse) {
            $path = Get-RelativeSourcePath $Root $file.FullName
            $findings.Add("Legacy production path still contains a file: $path")
        }
    }
}

# 核對自有 C++ 來源的最大行數，略過 SDK 與第三方標頭
function Test-FileSizes {
    param(
        [IO.FileInfo[]]$Sources,
        [string]$Root
    )

    foreach ($source in $Sources) {
        $relativePath = Get-RelativeSourcePath $Root $source.FullName
        if ($relativePath -like 'include\*' -or
            $relativePath -eq 'ThirdParty\nlohmann\json.hpp') {
            continue
        }
        $lineCount = @(Get-Content -LiteralPath $source.FullName).Count
        if ($lineCount -gt $maximumSourceLines) {
            $findings.Add(
                "Source exceeds $maximumSourceLines lines: " +
                "$relativePath ($lineCount)")
        }
    }
}

if (-not $ModuleRoot) {
    $repositoryRoot = Split-Path -Parent $PSScriptRoot
    $ModuleRoot = Join-Path $repositoryRoot 'src\efm\F-CK-1C_EFM'
}
$resolvedRoot = [IO.Path]::GetFullPath($ModuleRoot.TrimEnd('\', '/'))
if (-not (Test-Path -LiteralPath $resolvedRoot -PathType Container)) {
    throw "EFM module root does not exist: $resolvedRoot"
}

# 掃描來源並檢查架構與檔案限制
$sources = @(
    Get-ChildItem -LiteralPath $resolvedRoot -Recurse -File |
        Where-Object { $sourceExtensions -contains $_.Extension }
)
Test-CoreRoot $resolvedRoot
Test-LegacyPaths $resolvedRoot
Test-FileSizes $sources $resolvedRoot
Test-Includes $sources $resolvedRoot

# 回報累計的違規項目
if ($findings.Count -ne 0) {
    throw "EFM architecture check failed:`n$($findings -join "`n")"
}
Write-Output "EFM architecture check passed ($($sources.Count) source files)."
