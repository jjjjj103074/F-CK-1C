# 提供 EFM 建置配方、工具鏈選擇及原生建置的共用函式
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# 從執行此腳本的 PowerShell 安裝目錄載入公用模組
Import-Module (Join-Path $PSHOME 'Modules\Microsoft.PowerShell.Utility')

# 回傳指定檔案的 SHA256 雜湊
function Get-EfmSha256 {
    param([string]$Path)

    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

# 驗證指定儲存庫的建置配方後回傳設定表
# IncludeInstaller 控制是否讀取安裝來源與雜湊
function Get-EfmBuildProfile {
    param([string]$RepoRoot, [switch]$IncludeInstaller)

    # 載入建置配方 XML
    $profilePath = Join-Path $RepoRoot 'src\efm\EfmBuild.props'
    $settings = [Xml.XmlReaderSettings]::new()
    $settings.DtdProcessing = [Xml.DtdProcessing]::Prohibit
    $reader = [Xml.XmlReader]::Create($profilePath, $settings)
    try {
        $document = [Xml.XmlDocument]::new()
        $document.Load($reader)
    }
    finally { $reader.Dispose() }

    # 核對配方欄位與版本格式
    $values = @{}
    $names = @('EfmPlatformToolset', 'EfmHostArchitecture', 'EfmVCToolsVersion', 'EfmWindowsSdkVersion',
        'EfmCompilerVersion', 'EfmLinkerVersion', 'EfmCanonicalSourceRoot', 'EfmMsBuildVersion')
    if ($IncludeInstaller) {
        $names += 'EfmBuildToolsInstallerUrl', 'EfmBuildToolsInstallerSha256',
            'EfmWindowsSdkPackageVersion', 'EfmWindowsSdkCppSha256', 'EfmWindowsSdkCppX64Sha256'
    }
    foreach ($name in $names) {
        $nodes = $document.GetElementsByTagName($name)
        if ($nodes.Count -ne 1 -or [string]::IsNullOrWhiteSpace($nodes[0].InnerText)) {
            throw "建置設定缺少或重複：$name"
        }
        $values[$name] = $nodes[0].InnerText
    }
    foreach ($name in @('EfmVCToolsVersion', 'EfmWindowsSdkVersion', 'EfmCompilerVersion', 'EfmLinkerVersion', 'EfmMsBuildVersion')) {
        if ($values[$name] -notmatch '^\d+\.\d+\.\d+(\.\d+)?$') { throw "版本格式錯誤：$name" }
    }
    if ($values.EfmHostArchitecture -ne 'x64') { throw '建置配方需使用 x64 主機工具。' }
    return $values
}

# 依相對路徑列出原始碼與設定的 SHA256，供比對檢查前後的檔案內容
function Get-EfmSourceFingerprint {
    param([string]$RepoRoot)

    # 收集納入完整性比對的來源檔案
    $files = @(
        foreach ($directory in @('src\efm\F-CK-1C_EFM', 'src\efm\F-CK-1C_EFM_Tests', 'tools')) {
            Get-ChildItem -LiteralPath (Join-Path $RepoRoot $directory) -File -Recurse
        }
        Get-ChildItem -LiteralPath (Join-Path $RepoRoot 'src\efm') -File
        foreach ($directory in @('Cockpit', 'Input', 'FM')) {
            $path = Join-Path $RepoRoot $directory
            if (Test-Path -LiteralPath $path) { Get-ChildItem -LiteralPath $path -File -Recurse | Where-Object { $_.Extension -in @('.lua', '.jsonc') } }
        }
    ) | Where-Object { $_.Extension -in @('.cpp', '.c', '.cc', '.cxx', '.h', '.hh', '.hpp', '.hxx', '.inc', '.inl', '.ipp', '.tpp', '.ps1', '.mjs', '.props', '.targets', '.vcxproj', '.json', '.jsonc', '.txt', '.lua') } | Sort-Object FullName

    # 配對相對路徑與檔案雜湊
    $lines = foreach ($file in $files) {
        $relative = $file.FullName.Substring($RepoRoot.TrimEnd('\').Length + 1).Replace('\', '/')
        $relative + '=' + (Get-EfmSha256 $file.FullName)
    }
    return $lines -join "`n"
}

# 驗證 Visual Studio 工具版本及建置配方指定的 SDK 目錄
function Assert-EfmToolchain {
    param([hashtable]$Profile, [string]$ToolchainRoot, [string]$SdkRoot = '', [string]$MsBuildPath = '')

    $toolchain = [IO.Path]::GetFullPath($ToolchainRoot).TrimEnd('\')
    $instance = [IO.Directory]::GetParent($toolchain).Parent.Parent.Parent.FullName
    if (-not $MsBuildPath) { $MsBuildPath = Join-Path $instance 'MSBuild\Current\Bin\MSBuild.exe' }
    if (-not $SdkRoot) {
        $SdkRoot = if ($env:EFM_CI_SDK_ROOT) { $env:EFM_CI_SDK_ROOT } else { Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10' }
    }

    # 確認 MSBuild 與編譯工具屬於同一套 Visual Studio
    $allowedBuilds = @((Join-Path $instance 'MSBuild\Current\Bin\MSBuild.exe'), (Join-Path $instance 'MSBuild\Current\Bin\amd64\MSBuild.exe'))
    if ([IO.Path]::GetFullPath($MsBuildPath) -notin $allowedBuilds) { throw '請使用同一套 Visual Studio 的 MSBuild。' }

    # 核對編譯工具的版本
    foreach ($tool in @(
        @{ Path = $MsBuildPath; Version = $Profile.EfmMsBuildVersion },
        @{ Path = (Join-Path $toolchain 'bin\Hostx64\x64\cl.exe'); Version = $Profile.EfmCompilerVersion },
        @{ Path = (Join-Path $toolchain 'bin\Hostx64\x64\link.exe'); Version = $Profile.EfmLinkerVersion })) {
        if (-not (Test-Path -LiteralPath $tool.Path -PathType Leaf)) { throw "缺少編譯工具：$($tool.Path)" }
        $info = (Get-Item -LiteralPath $tool.Path).VersionInfo
        $actual = "$($info.FileMajorPart).$($info.FileMinorPart).$($info.FileBuildPart).$($info.FilePrivatePart)"
        if ($actual -ne $tool.Version) {
            throw "工具版本不符：$([IO.Path]::GetFileName($tool.Path))。預期：$($tool.Version)；目前：$actual。請依 docs/BUILD_DLL.md 安裝。"
        }
    }

    # 確認指定版本的 SDK 標頭與函式庫目錄存在
    foreach ($directory in @('Include', 'Lib')) {
        $path = Join-Path $SdkRoot "$directory\$($Profile.EfmWindowsSdkVersion)"
        if (-not (Test-Path -LiteralPath $path -PathType Container)) { throw "缺少 Windows SDK $($Profile.EfmWindowsSdkVersion)：$path" }
    }
}

# 從候選 Visual Studio 安裝項目選出符合配方的工具路徑與配方
function Select-EfmBuildTools {
    param([string]$RepoRoot, [object[]]$Instances, [string]$MsBuildPath = '', [string]$SdkRoot = '')

    $profile = Get-EfmBuildProfile $RepoRoot
    $requested = ''
    if ($MsBuildPath -and $MsBuildPath -ne 'MSBuild.exe') {
        $requested = (Get-Command $MsBuildPath -ErrorAction Stop).Source
    }

    # 選擇符合配方的 Visual Studio 安裝項目
    $mismatches = @()
    foreach ($instance in $Instances) {
        $toolchain = Join-Path $instance.installationPath ('VC\Tools\MSVC\' + $profile.EfmVCToolsVersion)
        $build = Join-Path $instance.installationPath 'MSBuild\Current\Bin\MSBuild.exe'
        $developerShell = Join-Path $instance.installationPath 'Common7\Tools\VsDevCmd.bat'
        if ($requested) {
            if (-not $requested.StartsWith($instance.installationPath + '\', [StringComparison]::OrdinalIgnoreCase)) { continue }
            $build = $requested
        }
        if ((Test-Path -LiteralPath $build) -and
            (Test-Path -LiteralPath (Join-Path $toolchain 'bin\Hostx64\x64\cl.exe'))) {
            try { Assert-EfmToolchain -Profile $profile -ToolchainRoot $toolchain -SdkRoot $SdkRoot -MsBuildPath $build }
            catch {
                if ($requested) { throw }
                $mismatches += $_.Exception.Message
                continue
            }
            return [pscustomobject]@{ MsBuild = $build; DeveloperShell = $developerShell; Toolchain = $toolchain; Profile = $profile }
        }
    }
    throw "找不到符合配方的 MSBuild，請依 docs/BUILD_DLL.md 安裝。`n$($mismatches -join "`n")"
}

# 從已安裝的 Visual Studio 選出符合建置配方的工具鏈
# 可指定 MSBuild 與 SDK 路徑，回傳工具路徑及配方
function Find-EfmBuildTools {
    param([string]$RepoRoot, [string]$MsBuildPath = '', [string]$SdkRoot = '')

    $vswherePath = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswherePath)) { throw '缺少 Visual Studio Installer，請依 docs/BUILD_DLL.md 安裝。' }
    # 依 UTF-8 解碼 Visual Studio 安裝清單
    $start = [Diagnostics.ProcessStartInfo]::new($vswherePath, '-all -products * -requires Microsoft.Component.MSBuild -format json -utf8')
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $true
    $start.StandardOutputEncoding = [Text.Encoding]::UTF8
    $process = [Diagnostics.Process]::Start($start)
    try {
        $json = $process.StandardOutput.ReadToEnd()
        $process.WaitForExit()
        if ($process.ExitCode -ne 0) { throw "無法讀取 Visual Studio 安裝清單（結束碼 $($process.ExitCode)）。" }
    }
    finally { $process.Dispose() }

    # 保留各套安裝為獨立的選擇項目
    $instances = $json | ConvertFrom-Json
    return Select-EfmBuildTools -RepoRoot $RepoRoot -Instances $instances -MsBuildPath $MsBuildPath -SdkRoot $SdkRoot
}

# 驗證文字可寫入建置批次檔並回傳引用後的參數
function ConvertTo-EfmBatchArgument {
    param([string]$Value)

    if ($Value -match '["\r\n\x00]') { throw '建置參數含無效字元。' }
    return '"' + $Value.Replace('%', '%%') + '"'
}

# 使用指定配方與工具重建 DLL 或測試執行檔，回傳產物、日誌、耗時及工具鏈
function Invoke-EfmNativeBuild {
    param([string]$RepoRoot, [ValidateSet('Dll', 'Tests')][string]$Target = 'Dll',
        [string]$MsBuildPath = '', [string]$LogDirectory = '', [switch]$Analyze)

    if ($env:OS -ne 'Windows_NT') { throw '請在 Windows 建置 EFM。' }
    $root = (Resolve-Path -LiteralPath $RepoRoot).Path
    $tools = Find-EfmBuildTools -RepoRoot $root -MsBuildPath $MsBuildPath
    if (-not (Test-Path -LiteralPath $tools.DeveloperShell)) { throw "找不到 Visual Studio 初始化腳本：$($tools.DeveloperShell)" }

    # 準備專案對應的建置批次檔及日誌路徑
    $projectName = if ($Target -eq 'Dll') { 'F-CK-1C_EFM' } else { 'F-CK-1C_EFM_Tests' }
    $project = Join-Path $root "src\efm\$projectName\$projectName.vcxproj"
    if (-not $LogDirectory) { $LogDirectory = Join-Path $root 'tmp\efm-build' }
    [IO.Directory]::CreateDirectory($LogDirectory) | Out-Null
    $LogDirectory = [IO.Path]::GetFullPath($LogDirectory)
    $log = Join-Path $LogDirectory ($Target.ToLowerInvariant() + '-build.log')
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    $helper = Join-Path $LogDirectory ('build-' + [Guid]::NewGuid().ToString('N') + '.cmd')
    $command = @(
        '@echo off', 'chcp 65001 >nul', 'setlocal DisableDelayedExpansion',
        ('call ' + (ConvertTo-EfmBatchArgument $tools.DeveloperShell) + ' -no_logo -arch=x64 -host_arch=x64 -vcvars_ver=' + $tools.Profile.EfmVCToolsVersion + ' -winsdk=' + $tools.Profile.EfmWindowsSdkVersion),
        'if errorlevel 1 exit /b %errorlevel%',
        'set "CL="', 'set "_CL_="', 'set "LINK="', 'set "_LINK_="',
        'set "VSLANG=1033"',
        ((ConvertTo-EfmBatchArgument $tools.MsBuild) + ' ' + (ConvertTo-EfmBatchArgument $project) +
            ' /noAutoResponse /t:Rebuild /p:Configuration=Release /p:Platform=x64 /p:UseEnv=false' +
            $(if ($Analyze) { ' /p:RunCodeAnalysis=true' } else { '' }) +
            ' /m /v:minimal /fl /flp:' + (ConvertTo-EfmBatchArgument ("LogFile=$log;Verbosity=normal;PerformanceSummary;ShowTimestamp;Encoding=UTF-8"))),
        'exit /b %errorlevel%'
    )
    [IO.File]::WriteAllText($helper, ($command -join "`r`n") + "`r`n", [Text.UTF8Encoding]::new($false))

    # 執行建置並計時
    $watch = [Diagnostics.Stopwatch]::StartNew()
    try {
        Push-Location -LiteralPath $root
        try {
            & $env:ComSpec /d /c $helper 2>&1 | ForEach-Object { "$_" } | Out-Host
            $buildCode = $LASTEXITCODE
        }
        finally { Pop-Location }
        if ($buildCode -ne 0) { throw "EFM $Target 建置失敗（結束碼 $buildCode）。`n紀錄：$log" }
    }
    finally {
        $watch.Stop()
        Remove-Item -LiteralPath $helper -ErrorAction SilentlyContinue
    }

    # 核對建置產物
    $extension = if ($Target -eq 'Dll') { 'dll' } else { 'exe' }
    $output = Join-Path $root "src\efm\x64\Release\$projectName.$extension"
    if (-not (Test-Path -LiteralPath $output)) { throw "找不到建置產物：$output" }
    return [pscustomobject]@{ Output = $output; Log = $log; Seconds = [math]::Round($watch.Elapsed.TotalSeconds, 2); Toolchain = $tools.Toolchain }
}
