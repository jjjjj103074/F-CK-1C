# 在暫存副本驗證座艙架構檢查器接受有效來源並拒絕違規案例
param(
    [string]$RepoRoot = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$resolvedRoot = if ($RepoRoot) {
    [IO.Path]::GetFullPath($RepoRoot)
} else {
    [IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
}
$checker = Join-Path $resolvedRoot 'tools\check_cockpit_architecture.ps1'
$utf8NoBom = [Text.UTF8Encoding]::new($false)

# 複製座艙、輸入映射、參數目錄及 C++ 寫入來源至指定測試目錄
function Copy-CheckerFixture {
    param([string]$Root)

    [IO.Directory]::CreateDirectory($Root) | Out-Null
    Copy-Item -LiteralPath (
        Join-Path $resolvedRoot 'Cockpit') `
        -Destination (Join-Path $Root 'Cockpit') -Recurse
    $inputDirectory = Join-Path $Root 'Input\F-CK-1C'
    [IO.Directory]::CreateDirectory(
        [IO.Path]::GetDirectoryName($inputDirectory)) | Out-Null
    Copy-Item -LiteralPath (
        Join-Path $resolvedRoot 'Input\F-CK-1C') `
        -Destination $inputDirectory -Recurse
    $catalogDirectory = Join-Path $Root 'src\efm\F-CK-1C_EFM\DcsIds'
    [IO.Directory]::CreateDirectory($catalogDirectory) | Out-Null
    Copy-Item -LiteralPath (
        Join-Path $resolvedRoot 'src\efm\F-CK-1C_EFM\DcsIds\CommandIds.json') `
        -Destination $catalogDirectory
    $bridgeDirectory = Join-Path $Root 'src\efm\F-CK-1C_EFM\DcsBridge\Internal'
    [IO.Directory]::CreateDirectory($bridgeDirectory) | Out-Null
    $writerSources = @(
        'CockpitBridge.cpp',
        'CockpitSnapshotExporter.cpp',
        'DebugTelemetry\DebugIndicatorExporter.cpp'
    )
    foreach ($name in $writerSources) {
        $destination = Join-Path $bridgeDirectory $name
        [IO.Directory]::CreateDirectory(
            [IO.Path]::GetDirectoryName($destination)) | Out-Null
        Copy-Item -LiteralPath (
            Join-Path $resolvedRoot "src\efm\F-CK-1C_EFM\DcsBridge\Internal\$name") `
            -Destination $destination
    }
}

# 對指定測試根目錄執行座艙架構檢查
function Invoke-FixtureChecker {
    param([string]$Root)

    & $checker -RepoRoot $Root | Out-Null
}

# 套用測試資料並核對檢查器拒絕時的訊息
function Assert-Rejected {
    param(
        [scriptblock]$Arrange,
        [string]$ExpectedMessage,
        [string]$Root
    )

    & $Arrange
    try {
        Invoke-FixtureChecker $Root
    }
    catch {
        if ($_.Exception.Message -notlike "*$ExpectedMessage*") {
            throw
        }
        return
    }
    throw "Checker accepted invalid fixture: $ExpectedMessage"
}

$temporaryRoot = [IO.Path]::GetFullPath(
    (Join-Path ([IO.Path]::GetTempPath()) (
        'fck1c_cockpit_architecture_' + [Guid]::NewGuid())))
try {
    # 建立並驗證未修改的測試資料
    Copy-CheckerFixture $temporaryRoot
    Invoke-FixtureChecker $temporaryRoot

    # 驗證對已登錄原始 DCS 參數的引用
    $rawReferenceScript = Join-Path (
        $temporaryRoot) 'Cockpit\Scripts\RawReference.lua'
    [IO.File]::WriteAllText(
        $rawReferenceScript,
        "local raw = get_param_handle(dcs_cockpit_params.RadarMode)`r`n",
        $utf8NoBom)
    Invoke-FixtureChecker $temporaryRoot
    Remove-Item -LiteralPath $rawReferenceScript -Force

    # 驗證重複的 Lua 參數寫入來源遭拒
    $duplicateLuaWriter = Join-Path $temporaryRoot 'Cockpit\Scripts\DuplicateWriter.lua'
    Assert-Rejected {
        [IO.File]::WriteAllText(
            $duplicateLuaWriter,
            "local duplicate = get_param_handle(`"AIM9_TONE_STATE`")`r`nduplicate:set(1)`r`n",
            $utf8NoBom)
    } 'Parameter has multiple writers' $temporaryRoot
    Remove-Item -LiteralPath $duplicateLuaWriter -Force
    Invoke-FixtureChecker $temporaryRoot

    # 驗證 C++ 參數寫入邊界
    $badWriter = Join-Path (
        $temporaryRoot) 'src\efm\F-CK-1C_EFM\DcsBridge\Internal\BadWriter.cpp'
    Assert-Rejected {
        [IO.File]::WriteAllText(
            $badWriter,
            'cockpit_parameter_writer(' +
            'DcsIds::CockpitParams::CockpitSnapshotAvailable);',
            $utf8NoBom)
    } 'Parameter has multiple writers' $temporaryRoot
    Remove-Item -LiteralPath $badWriter -Force

    Assert-Rejected {
        [IO.File]::WriteAllText(
            $badWriter,
            'pfn_ed_cockpit_update_parameter_with_number(handle, value);',
            $utf8NoBom)
    } 'Direct cockpit numeric update API is forbidden' $temporaryRoot
    Remove-Item -LiteralPath $badWriter -Force

    # 驗證模擬器接口失敗時的資料發布契約
    $weaponSystem = Join-Path (
        $temporaryRoot) 'Cockpit\Scripts\Systems\weapon_system.lua'
    $originalWeaponSystem = [IO.File]::ReadAllText($weaponSystem)
    Assert-Rejected {
        $withoutFailurePublish = $originalWeaponSystem.Replace(
            'publish_station_observation(false, 0, NO_STATION)',
            '-- unavailable observation removed')
        [IO.File]::WriteAllText(
            $weaponSystem,
            $withoutFailurePublish,
            $utf8NoBom)
    } 'Selected-station API failure must publish' $temporaryRoot
    [IO.File]::WriteAllText(
        $weaponSystem,
        $originalWeaponSystem,
        $utf8NoBom)

    # 驗證參數目錄與 Lua 介面限制
    $badScript = Join-Path $temporaryRoot 'Cockpit\Scripts\Bad.lua'
    Assert-Rejected {
        [IO.File]::WriteAllText(
            $badScript,
            "local bad = get_param_handle(`"NOT_CATALOGUED`")`r`nbad:get()`r`n",
            $utf8NoBom)
    } 'Uncatalogued parameter literal' $temporaryRoot
    Remove-Item -LiteralPath $badScript -Force

    Assert-Rejected {
        [IO.File]::WriteAllText(
            $badScript,
            "local host = create_sound_host(`"BAD`", `"HEADPHONES`", 0, 0, 0)`r`n",
            $utf8NoBom)
    } 'create_sound_host is used outside its adapter' $temporaryRoot
    Remove-Item -LiteralPath $badScript -Force

    # 驗證裝置識別與檔案所有權
    $devicesPath = Join-Path $temporaryRoot 'Cockpit\Scripts\devices.lua'
    $devices = [IO.File]::ReadAllText($devicesPath).Replace('Gear = 1', 'Gear = 10')
    Assert-Rejected {
        [IO.File]::WriteAllText($devicesPath, $devices, $utf8NoBom)
    } 'Stable device ID missing or changed' $temporaryRoot

    $removedGear = Join-Path (
        $temporaryRoot) 'Cockpit\Scripts\Systems\gear_system.lua'
    Assert-Rejected {
        [IO.File]::WriteAllText(
            $removedGear,
            'local dev = GetSelf()',
            $utf8NoBom)
    } 'Removed cockpit device file was restored' $temporaryRoot

    $removedAutopilot = Join-Path (
        $temporaryRoot) 'Cockpit\Scripts\Systems\autopilot_system.lua'
    Assert-Rejected {
        [IO.File]::WriteAllText(
            $removedAutopilot,
            'local dev = GetSelf()',
            $utf8NoBom)
    } 'Removed cockpit device file was restored' $temporaryRoot

    # 驗證除錯頁顯示行為與文字區塊配置
    $debugPage = Join-Path (
        $temporaryRoot) 'Cockpit\Scripts\DebugIndicator\DebugIndicator_page.lua'
    $originalDebugPage = [IO.File]::ReadAllText($debugPage)
    Assert-Rejected {
        [IO.File]::AppendAllText(
            $debugPage,
            "dispatch_action(nil, 1, 1)`r`n",
            $utf8NoBom)
    } 'Debug Indicator Lua must remain display-only' $temporaryRoot
    [IO.File]::WriteAllText($debugPage, $originalDebugPage, $utf8NoBom)

    Assert-Rejected {
        $missingTextBlock = $originalDebugPage.Replace(
            'cockpit_params.DebugIndicatorText6,',
            'cockpit_params.DebugIndicatorText5,')
        [IO.File]::WriteAllText(
            $debugPage,
            $missingTextBlock,
            $utf8NoBom)
    } 'six text-block' $temporaryRoot
    [IO.File]::WriteAllText($debugPage, $originalDebugPage, $utf8NoBom)

    # 驗證除錯顯示與自動駕駛輸入的按下值
    $debugKeyboard = Join-Path (
        $temporaryRoot) 'Input\F-CK-1C\keyboard\default.lua'
    $originalDebugKeyboard = [IO.File]::ReadAllText($debugKeyboard)
    Assert-Rejected {
        $zeroValueBinding = $originalDebugKeyboard.Replace(
            'down = device_commands.DebugIndicatorToggle, value_down = 1.0',
            'down = device_commands.DebugIndicatorToggle, value_down = 0.0')
        [IO.File]::WriteAllText(
            $debugKeyboard,
            $zeroValueBinding,
            $utf8NoBom)
    } 'must emit value_down=1.0' $temporaryRoot
    [IO.File]::WriteAllText(
        $debugKeyboard,
        $originalDebugKeyboard,
        $utf8NoBom)

    Assert-Rejected {
        $missingAutopilotPressValue = $originalDebugKeyboard.Replace(
            'down = device_commands.APPitchAltitudeHold, value_down = 1.0',
            'down = device_commands.APPitchAltitudeHold')
        [IO.File]::WriteAllText(
            $debugKeyboard,
            $missingAutopilotPressValue,
            $utf8NoBom)
    } 'APPitchAltitudeHold must emit value_down=1.0' $temporaryRoot
    [IO.File]::WriteAllText(
        $debugKeyboard,
        $originalDebugKeyboard,
        $utf8NoBom)

    # 驗證顯示器使用磁航向資料
    $hmcsSystem = Join-Path (
        $temporaryRoot) 'Cockpit\Scripts\Systems\hmcs_system.lua'
    $originalHmcsSystem = [IO.File]::ReadAllText($hmcsSystem)
    Assert-Rejected {
        $worldYawFallback = $originalHmcsSystem.Replace(
            'try_sensor_call("getMagneticHeading")',
            'try_sensor_call("getHeading")')
        [IO.File]::WriteAllText(
            $hmcsSystem,
            $worldYawFallback,
            $utf8NoBom)
    } 'must use getMagneticHeading' $temporaryRoot
    [IO.File]::WriteAllText(
        $hmcsSystem,
        $originalHmcsSystem,
        $utf8NoBom)

    # 驗證除錯顯示在螢幕座標註冊
    $deviceInit = Join-Path $temporaryRoot 'Cockpit\Scripts\device_init.lua'
    $originalDeviceInit = [IO.File]::ReadAllText($deviceInit)
    Assert-Rejected {
        $wrongIndicatorType = $originalDeviceInit.Replace(
            '{ "ccControlsIndicatorBase", LockOn_Options.script_path .. ' +
            '"DebugIndicator/DebugIndicator_init.lua" }',
            '{ "ccIndicator", LockOn_Options.script_path .. ' +
            '"DebugIndicator/DebugIndicator_init.lua" }')
        [IO.File]::WriteAllText(
            $deviceInit,
            $wrongIndicatorType,
            $utf8NoBom)
    } 'screen-space ccControlsIndicatorBase host' $temporaryRoot
    Write-Output 'Cockpit architecture checker fixtures passed.'
}
finally {
    $systemTemp = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if (-not $temporaryRoot.StartsWith(
        $systemTemp,
        [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Refusing to remove a fixture outside the system temp directory.'
    }
    if (Test-Path -LiteralPath $temporaryRoot) {
        Remove-Item -LiteralPath $temporaryRoot -Recurse -Force
    }
}
