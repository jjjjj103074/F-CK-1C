# 建立指定儲存庫的座艙來源、裝置、命令與參數清單，並支援只輸出參數 CSV
[CmdletBinding()]
param(
    [string]$RepoRoot = "",
    [switch]$ParametersOnly
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$InventoryRepoRoot = if ([string]::IsNullOrWhiteSpace($RepoRoot)) {
    Split-Path -Parent $PSScriptRoot
} else {
    [System.IO.Path]::GetFullPath($RepoRoot)
}
$Utf8NoBom = [System.Text.UTF8Encoding]::new($false)
$OutputRoot = Join-Path $InventoryRepoRoot "tmp\cockpit-inventory"
$CommandCatalogPath = Join-Path $InventoryRepoRoot "src\efm\F-CK-1C_EFM\DcsIds\CommandIds.json"

# 取得指定檔案的儲存庫相對路徑，並統一使用斜線分隔
function Get-RelativePath {
    param([string]$Path)

    $root = [System.IO.Path]::GetFullPath($InventoryRepoRoot).TrimEnd("\", "/") + "\"
    $fullPath = [System.IO.Path]::GetFullPath($Path)
    if (-not $fullPath.StartsWith($root, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Path is outside repository: $fullPath"
    }
    return $fullPath.Substring($root.Length).Replace("\", "/")
}

# 回傳指定檔案的全文
function Get-Text {
    param([string]$Path)

    return [System.IO.File]::ReadAllText($Path)
}

# 回傳文字行數，不計結尾換行產生的空列
function Get-LineCount {
    param([string]$Text)

    if ($Text.Length -eq 0) {
        return 0
    }
    $lineBreaks = [regex]::Matches($Text, "\r\n|\n").Count
    if ($Text.EndsWith("`n")) {
        return $lineBreaks
    }
    return $lineBreaks + 1
}

# 回傳依路徑排序的座艙腳本與模組契約來源
function Get-InventorySourceFiles {
    $cockpitFiles = @(Get-ChildItem (Join-Path $InventoryRepoRoot "Cockpit\Scripts") -Recurse -File |
        Sort-Object FullName)
    $contractPaths = @(
        "F-CK-1C.lua",
        "Input\F-CK-1C\joystick\default.lua",
        "Input\F-CK-1C\keyboard\default.lua",
        "src\efm\F-CK-1C_EFM\DcsIds\CommandIds.json",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\CockpitBridge.cpp",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\CockpitBridge.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\CockpitParameterEndpoint.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\CockpitParameterEvents.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\CockpitSnapshotExporter.cpp",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\CockpitSnapshotExporter.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\DebugTelemetry\DebugIndicatorCommandHandler.cpp",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\DebugTelemetry\DebugIndicatorCommandHandler.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\DebugTelemetry\DebugIndicatorExporter.cpp",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\DebugTelemetry\DebugIndicatorExporter.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\DcsCommandRouter.cpp",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\DcsCommandRouter.h",
        "src\efm\F-CK-1C_EFM\DcsBridge\Internal\LegacyDebugInfoAdapter.h",
        "src\efm\F-CK-1C_EFM\Core\Contracts\CockpitContracts.h",
        "src\efm\F-CK-1C_EFM\Core\Contracts\Commands.h",
        "src\efm\F-CK-1C_EFM\Core\Contracts\FrameContracts.h"
    )

    # 核對必要的契約來源檔案
    $contractFiles = foreach ($relativePath in $contractPaths) {
        $path = Join-Path $InventoryRepoRoot $relativePath
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Required inventory source is missing: $relativePath"
        }
        Get-Item -LiteralPath $path
    }
    return @($cockpitFiles + $contractFiles | Sort-Object FullName)
}

# 將非空的清單資料轉為帶 CRLF 的 CSV 文字
function ConvertTo-StableCsv {
    param([object[]]$Rows)

    if ($Rows.Count -eq 0) {
        throw "Inventory artifact cannot be empty."
    }
    $csv = $Rows | ConvertTo-Csv -NoTypeInformation
    return (($csv -join "`r`n") + "`r`n")
}

# 依指定檔案生成包含相對路徑、長度、行數及雜湊的 CSV
function New-SourceManifest {
    param([System.IO.FileInfo[]]$Files)

    $rows = foreach ($file in $Files) {
        $text = Get-Text $file.FullName
        $hasher = [Security.Cryptography.SHA256]::Create()
        try {
            $digest = $hasher.ComputeHash([IO.File]::ReadAllBytes($file.FullName))
            [pscustomobject]@{
                Path = Get-RelativePath $file.FullName
                Bytes = $file.Length
                Lines = Get-LineCount $text
                SHA256 = [BitConverter]::ToString($digest).Replace('-', '')
            }
        } finally {
            $hasher.Dispose()
        }
    }
    return ConvertTo-StableCsv @($rows)
}

# 從裝置初始化文字擷取區域變數與裝置名稱的對照表
function Get-DeviceVariableMap {
    param([string]$Text)

    $map = @{}
    $pattern = 'local\s+(\w+)\s*=\s*devices\s+and\s+devices\.(\w+)'
    foreach ($match in [regex]::Matches($Text, $pattern)) {
        $map[$match.Groups[1].Value] = $match.Groups[2].Value
    }
    return $map
}

# 擷取座艙初始化的裝置及顯示器註冊，輸出載入清單 CSV
function New-DeviceLoadChain {
    $path = Join-Path $InventoryRepoRoot "Cockpit\Scripts\device_init.lua"
    $text = Get-Text $path
    $deviceMap = Get-DeviceVariableMap $text
    $rows = [System.Collections.Generic.List[object]]::new()

    # 擷取座艙裝置註冊
    $creatorPattern = '(?s)creators\[(\w+)\]\s*=\s*\{\s*"([^"]+)"\s*,\s*LockOn_Options\.script_path\s*\.\.\s*"([^"]+)"'
    $order = 0
    foreach ($match in [regex]::Matches($text, $creatorPattern)) {
        $order++
        $variable = $match.Groups[1].Value
        $device = if ($deviceMap.ContainsKey($variable)) { $deviceMap[$variable] } else { $variable }
        $rows.Add([pscustomobject]@{
            Order = $order
            Kind = "Device"
            Device = $device
            Class = $match.Groups[2].Value
            Script = "Cockpit/Scripts/" + $match.Groups[3].Value
        })
    }

    # 擷取座艙顯示器註冊
    $indicatorPattern = 'indicators\[#indicators\s*\+\s*1\]\s*=\s*\{\s*"([^"]+)"\s*,\s*LockOn_Options\.script_path\s*\.\.\s*"([^"]+)"'
    foreach ($match in [regex]::Matches($text, $indicatorPattern)) {
        $order++
        $rows.Add([pscustomobject]@{
            Order = $order
            Kind = "Indicator"
            Device = ""
            Class = $match.Groups[1].Value
            Script = "Cockpit/Scripts/" + $match.Groups[2].Value
        })
    }

    # 驗證裝置與顯示器的腳本齊全
    $deviceCount = @($rows | Where-Object Kind -eq "Device").Count
    $indicatorCount = @($rows | Where-Object Kind -eq "Indicator").Count
    if ($deviceCount -eq 0 -or $indicatorCount -eq 0) {
        throw "Device and indicator declarations must be present in device_init.lua."
    }
    foreach ($row in $rows) {
        if (-not (Test-Path -LiteralPath (Join-Path $InventoryRepoRoot $row.Script) -PathType Leaf)) {
            throw "Device or indicator script is missing: $($row.Script)"
        }
    }
    return ConvertTo-StableCsv @($rows)
}

# 以指定樣式統計各檔案的引用次數，輸出相對路徑及次數
function Get-ReferenceSummary {
    param(
        [System.IO.FileInfo[]]$Files,
        [string]$Pattern
    )

    $references = foreach ($file in $Files) {
        $count = [regex]::Matches((Get-Text $file.FullName), $Pattern).Count
        if ($count -gt 0) {
            "$(Get-RelativePath $file.FullName):$count"
        }
    }
    return @($references) -join ";"
}

# 統計命令在指定 Lua 檔案及區域別名中的引用，輸出各檔案的次數
function Get-CommandReferenceSummary {
    param(
        [System.IO.FileInfo[]]$Files,
        [string]$CommandName
    )

    $references = foreach ($file in $Files) {
        $text = Get-Text $file.FullName
        $aliases = @("device_commands")
        $aliasPattern = 'local\s+(\w+)\s*=\s*device_commands\b'
        $aliases += @([regex]::Matches($text, $aliasPattern) |
            ForEach-Object { $_.Groups[1].Value })
        $owners = @($aliases | Sort-Object -Unique | ForEach-Object { [regex]::Escape($_) })
        $pattern = "\b(?:$($owners -join '|'))\.$([regex]::Escape($CommandName))\b"
        $count = [regex]::Matches($text, $pattern).Count
        if ($count -gt 0) {
            "$(Get-RelativePath $file.FullName):$count"
        }
    }
    return @($references) -join ";"
}

# 從指定輸入檔案取得命令明列的座艙裝置，回傳排序且不重複的名稱
function Get-CockpitTargets {
    param(
        [System.IO.FileInfo[]]$InputFiles,
        [string]$CommandName
    )

    $targets = [System.Collections.Generic.HashSet[string]]::new()
    foreach ($file in $InputFiles) {
        foreach ($line in [System.IO.File]::ReadAllLines($file.FullName)) {
            if ($line -notmatch "device_commands\.$([regex]::Escape($CommandName))\b") {
                continue
            }
            $match = [regex]::Match($line, 'cockpit_device_id\s*=\s*devices\.(\w+)')
            if ($match.Success) {
                [void]$targets.Add($match.Groups[1].Value)
            }
        }
    }
    return @($targets | Sort-Object) -join ";"
}

# 依命令目錄列出自訂命令路由、座艙目標與 Lua 引用的 CSV
function New-CommandRouting {
    param([object]$Catalog)

    $inputFiles = @(Get-ChildItem (Join-Path $InventoryRepoRoot "Input\F-CK-1C") -Recurse -File -Filter "*.lua" |
        Sort-Object FullName)
    $cockpitFiles = @(Get-ChildItem (Join-Path $InventoryRepoRoot "Cockpit\Scripts") -Recurse -File -Filter "*.lua" |
        Sort-Object FullName)
    $rows = foreach ($command in $Catalog.commands) {
        [pscustomobject]@{
            Name = $command.name
            Id = $command.value
            Route = $command.route
            CockpitTarget = Get-CockpitTargets $inputFiles $command.name
            InputReferences = Get-CommandReferenceSummary $inputFiles $command.name
            CockpitLuaReferences = Get-CommandReferenceSummary $cockpitFiles $command.name
        }
    }
    return ConvertTo-StableCsv @($rows)
}

# 依命令目錄輸出 EFM 忽略的 DCS 命令及其 Lua 引用 CSV
function New-DcsActionUsage {
    param([object]$Catalog)

    $files = @(Get-ChildItem (Join-Path $InventoryRepoRoot "Cockpit\Scripts") -Recurse -File -Filter "*.lua")
    $files += @(Get-ChildItem (Join-Path $InventoryRepoRoot "Input\F-CK-1C") -Recurse -File -Filter "*.lua")
    $files = @($files | Sort-Object FullName -Unique)
    $rows = foreach ($command in $Catalog.efm_ignored_dcs_commands) {
        $pattern = "\b$([regex]::Escape($command.name))\b"
        [pscustomobject]@{
            Name = $command.name
            Id = $command.value
            References = Get-ReferenceSummary $files $pattern
            Reason = $command.reason
        }
    }
    return ConvertTo-StableCsv @($rows)
}

# 回傳自訂座艙參數符號與 DCS 參數值的對照表
function Get-ParamNameMap {
    param([object]$Catalog)

    $map = @{}
    foreach ($parameter in $Catalog.cockpit_params) {
        $map[$parameter.name] = $parameter.value
    }
    return $map
}

# 回傳指定物件屬性的值，缺少屬性時回傳空值
function Get-OptionalObjectProperty {
    param(
        [object]$Value,
        [string]$Name
    )

    $property = $Value.PSObject.Properties[$Name]
    if ($null -eq $property) { return $null }
    return $property.Value
}

# 依 Lua 文字中指定變數的呼叫判定參數把手的讀寫類型
function Get-HandleAccess {
    param(
        [string]$Text,
        [string]$Variable
    )

    $escaped = [regex]::Escape($Variable)
    $reads = [regex]::Matches($Text, "\b$escaped\s*:\s*get\s*\(").Count
    $reads += [regex]::Matches($Text, "\bnum\s*\(\s*$escaped\s*\)").Count
    $writes = [regex]::Matches($Text, "\b$escaped\s*:\s*set\s*\(").Count
    if ($reads -gt 0 -and $writes -gt 0) { return "ReadWrite" }
    if ($writes -gt 0) { return "Write" }
    if ($reads -gt 0) { return "Read" }
    return "HandleOnly"
}

# 從指定 Lua 檔取得字串與生成座艙參數把手及其存取資料
function Get-LuaHandleRows {
    param(
        [System.IO.FileInfo]$File,
        [hashtable]$ParamMap
    )

    $rows = [System.Collections.Generic.List[object]]::new()
    $text = Get-Text $File.FullName
    $path = Get-RelativePath $File.FullName

    # 辨識以字串取得的參數把手
    $literalPattern = 'local\s+(\w+)\s*=\s*get_param_handle\("([A-Z0-9_]+)"\)'
    foreach ($match in [regex]::Matches($text, $literalPattern)) {
        $access = Get-HandleAccess $text $match.Groups[1].Value
        $valueReadPattern = [regex]::Escape($match.Value) + '\s*:\s*get\s*\('
        if ($access -eq "HandleOnly" -and $text -match $valueReadPattern) {
            $access = "Read"
        }
        $rows.Add([pscustomobject]@{
            Parameter = $match.Groups[2].Value
            Access = $access
            Layer = "Lua"
            Source = $path
        })
    }

    # 解析生成符號對應的參數把手
    $generatedPattern = 'local\s+(\w+)\s*=\s*get_param_handle\(cockpit_params\.(\w+)\)'
    foreach ($match in [regex]::Matches($text, $generatedPattern)) {
        $key = $match.Groups[2].Value
        if (-not $ParamMap.ContainsKey($key)) {
            throw "Unknown generated cockpit parameter '$key' in $path."
        }
        $rows.Add([pscustomobject]@{
            Parameter = $ParamMap[$key]
            Access = Get-HandleAccess $text $match.Groups[1].Value
            Layer = "Lua"
            Source = $path
        })
    }
    return @($rows)
}

# 從指定 Lua 檔擷取直接參數讀取及動態名稱前綴的寫入資料
function Get-DirectAndDynamicParamRows {
    param([System.IO.FileInfo]$File)

    $rows = [System.Collections.Generic.List[object]]::new()
    $text = Get-Text $File.FullName
    $path = Get-RelativePath $File.FullName

    # 擷取直接讀取的參數
    $directPattern = 'get_param_handle\("([A-Z0-9_]+)"\)\s*:\s*get\s*\('
    foreach ($match in [regex]::Matches($text, $directPattern)) {
        $rows.Add([pscustomobject]@{
            Parameter = $match.Groups[1].Value
            Access = "Read"
            Layer = "Lua"
            Source = $path
        })
    }

    # 擷取動態名稱的參數寫入
    foreach ($prefix in @("HMCS_HDG_SLOT_TICK_", "HMCS_HDG_SLOT_LABEL_")) {
        if ($text.Contains('get_param_handle("' + $prefix + '" ..')) {
            $rows.Add([pscustomobject]@{
                Parameter = $prefix + "*"
                Access = "Write"
                Layer = "Lua"
                Source = $path
            })
        }
    }
    return @($rows)
}

# 從顯示頁面找出字串參數的讀取項目，排除已有項目
function Get-PresentationRows {
    param(
        [object[]]$ExistingRows,
        [System.IO.FileInfo[]]$PresentationFiles
    )

    $existing = [System.Collections.Generic.HashSet[string]]::new()
    foreach ($row in $ExistingRows) {
        [void]$existing.Add("$($row.Parameter)|$($row.Source)")
    }
    $rows = [System.Collections.Generic.List[object]]::new()
    $pattern = '"((?:AP_|AIM9_|HMCS_|RADAR|WS_|FM_)[A-Z0-9_]+)"'
    foreach ($file in $PresentationFiles) {
        $text = Get-Text $file.FullName
        $path = Get-RelativePath $file.FullName
        foreach ($match in [regex]::Matches($text, $pattern)) {
            $parameter = $match.Groups[1].Value
            if ($parameter -in @("HMCS_HDG_SLOT_TICK_", "HMCS_HDG_SLOT_LABEL_")) {
                $parameter += "*"
            }
            if ($existing.Add("$parameter|$path")) {
                $rows.Add([pscustomobject]@{
                    Parameter = $parameter
                    Access = "PresentationRead"
                    Layer = "Lua"
                    Source = $path
                })
            }
        }
    }
    return @($rows)
}

# 從顯示頁面擷取生成符號對應的參數讀取項目，排除已有項目
function Get-GeneratedPresentationRows {
    param(
        [object[]]$ExistingRows,
        [System.IO.FileInfo[]]$PresentationFiles,
        [hashtable]$ParamMap
    )

    $existing = [System.Collections.Generic.HashSet[string]]::new()
    foreach ($row in $ExistingRows) {
        [void]$existing.Add("$($row.Parameter)|$($row.Source)")
    }
    $rows = [System.Collections.Generic.List[object]]::new()
    foreach ($file in $PresentationFiles) {
        $text = Get-Text $file.FullName
        $path = Get-RelativePath $file.FullName
        foreach ($match in [regex]::Matches(
            $text,
            '(?<![A-Za-z0-9_])cockpit_params\.([A-Za-z_][A-Za-z0-9_]*)')) {
            $name = $match.Groups[1].Value
            if (-not $ParamMap.ContainsKey($name)) {
                throw "Unknown generated cockpit parameter '$name' in $path."
            }
            $parameter = $ParamMap[$name]
            if ($existing.Add("$parameter|$path")) {
                $rows.Add([pscustomobject]@{
                    Parameter = $parameter
                    Access = "PresentationRead"
                    Layer = "Lua"
                    Source = $path
                })
            }
        }
    }
    return @($rows)
}

# 由 C++ 註冊與目錄記載取得參數寫入與讀取來源
function Get-CppParameterRows {
    param([object]$Catalog)

    $rows = [Collections.Generic.List[object]]::new()
    $parametersByName = @{}
    foreach ($parameter in $Catalog.cockpit_params) {
        $parametersByName[[string]$parameter.name] = $parameter
    }
    $cppRoot = Join-Path $InventoryRepoRoot 'src\efm\F-CK-1C_EFM'

    # 擷取 C++ 參數寫入者的註冊
    $writerPattern = (
        'cockpit_parameter_writer\s*\(\s*' +
        '(?:DcsIds::)?CockpitParams::([A-Za-z_][A-Za-z0-9_]*)\s*\)')
    foreach ($file in Get-ChildItem $cppRoot -Recurse -File -Include '*.cpp','*.h') {
        $text = Get-Text $file.FullName
        foreach ($match in [regex]::Matches($text, $writerPattern)) {
            $name = $match.Groups[1].Value
            if (-not $parametersByName.ContainsKey($name)) {
                throw "C++ registers unknown cockpit writer parameter: $name"
            }
            $rows.Add([pscustomobject]@{
                Parameter = $parametersByName[$name].value
                Access = "Write"
                Layer = "C++"
                Source = Get-RelativePath $file.FullName
            })
        }
    }

    foreach ($parameter in $Catalog.cockpit_params) { # 加入目錄宣告的參數讀取來源
        $reader = Get-OptionalObjectProperty $parameter 'cpp_reader'
        if ($null -ne $reader) {
            $rows.Add([pscustomobject]@{
                Parameter = $parameter.value
                Access = "Read"
                Layer = "C++"
                Source = $reader
            })
        }
    }
    foreach ($parameter in $Catalog.raw_dcs_cockpit_params) {
        $reader = Get-OptionalObjectProperty $parameter 'cpp_reader'
        if ($null -eq $reader) { continue }
        $rows.Add([pscustomobject]@{
            Parameter = $parameter.value
            Access = "Read"
            Layer = "C++"
            Source = $reader
        })
    }
    return @($rows)
}

# 依參數目錄彙整座艙 Lua 與 C++ 存取來源，分類檢查後回傳 CSV
function New-ParameterAccess {
    param([object]$Catalog)

    $luaFiles = @(Get-ChildItem (Join-Path $InventoryRepoRoot "Cockpit\Scripts") -Recurse -File -Filter "*.lua" |
        Sort-Object FullName)
    $paramMap = Get-ParamNameMap $Catalog

    # 擷取 Lua 把手的參數存取
    $handleRows = @(foreach ($file in $luaFiles) {
        Get-LuaHandleRows $file $paramMap
        Get-DirectAndDynamicParamRows $file
    })

    # 補足座艙頁面的參數讀取
    $presentationFiles = @($luaFiles | Where-Object {
        $path = Get-RelativePath $_.FullName
        $path -like "Cockpit/Scripts/HMCS/*_page.lua" -or
            $path -like "Cockpit/Scripts/ControlsIndicator/*_page.lua"
    })
    $literalPresentationRows = @(
        Get-PresentationRows $handleRows $presentationFiles)
    $generatedPresentationRows = @(Get-GeneratedPresentationRows (
        $handleRows + $literalPresentationRows) $presentationFiles $paramMap)

    # 合併 C++ 參數存取並移除重複列
    $cppRows = @(Get-CppParameterRows $Catalog)
    $ordered = @(
        $handleRows +
        $literalPresentationRows +
        $generatedPresentationRows +
        $cppRows |
        Sort-Object Parameter, Layer, Source, Access -Unique)

    # 檢查每個把手都有對應的存取類型
    $unknownRows = @($ordered | Where-Object Access -eq "HandleOnly")
    if ($unknownRows.Count -gt 0) {
        $sources = @($unknownRows | ForEach-Object { "$($_.Parameter) in $($_.Source)" })
        throw "Unclassified cockpit parameter handles:`n - $($sources -join "`n - ")"
    }
    return ConvertTo-StableCsv $ordered
}

# 回傳依檔名索引的完整座艙清單 CSV 內容
function Get-ArtifactContents {
    param([object]$Catalog)

    $files = Get-InventorySourceFiles
    return [ordered]@{
        "source-manifest.csv" = New-SourceManifest $files
        "device-load-chain.csv" = New-DeviceLoadChain
        "command-routing.csv" = New-CommandRouting $Catalog
        "dcs-action-usage.csv" = New-DcsActionUsage $Catalog
        "parameter-access.csv" = New-ParameterAccess $Catalog
    }
}

# 將指定的各份 CSV 以檔名寫入座艙清單輸出目錄
function Write-InventoryArtifacts {
    param([System.Collections.IDictionary]$Artifacts)

    [void](New-Item -ItemType Directory -Path $OutputRoot -Force)
    foreach ($name in $Artifacts.Keys) {
        $path = Join-Path $OutputRoot $name
        [System.IO.File]::WriteAllText($path, $Artifacts[$name], $Utf8NoBom)
        Write-Host "Generated $path"
    }
}

$catalog = Get-Content -LiteralPath $CommandCatalogPath -Raw | ConvertFrom-Json
if ($ParametersOnly) {
    New-ParameterAccess $catalog
    return
}
Write-InventoryArtifacts (Get-ArtifactContents $catalog)
