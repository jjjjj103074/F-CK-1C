local self_ID = "F-CK-1C_Mod"
local logger = log

-- 使用 DCS 記錄器輸出模組資訊訊息
local function log_info(msg)
    if logger and logger.info then logger.info(msg) end
end

-- 使用 DCS 記錄器輸出模組錯誤訊息
local function log_error(msg)
    if logger and logger.error then logger.error(msg) end
end

local FCK1C_VERSION = "v0.2.1-dev"

declare_plugin(self_ID, {
    image = "F-CK-1C.png",
    installed = true,
    dirName = current_mod_path,
    displayName = _("F-CK-1C Module"),
    developerName = _("F-CK-1C Development Team"),

    fileMenuName = _("F-CK-1C"),
    update_id = "F-CK-1C_Mod",
    version = FCK1C_VERSION,
    state = "installed",
    info = _("F-CK-1C multirole fighter module. Contains aircraft configuration, liveries and mission samples for testing and AI use."),

    binaries = { "F-CK-1C_EFM.dll" },

    Skins = {
        {
            name = _("F-CK-1C Skins"),
            dir = "Liveries",
        },
    },

    Missions = {
        {
            name = _("F-CK-1C Training"),
            dir = "Missions",
            CLSID = "{F-CK-1C missions}",
        },
    },

    LogBook = {
        {
            name = _("F-CK-1C Operations"),
            type = "F-CK-1C_Mod",
        },
    },

    Options = {
        {
            name = _("F-CK-1C Settings"),
            nameId = "F-CK-1C",
            dir = "Options",
            CLSID = "{F-CK-1C options}",
        },
    },

    InputProfiles = {
        ["F-CK-1C"] = current_mod_path .. "/Input/F-CK-1C/",
    },
})

-- 掛載 DCS 可查找的模型 塗裝 聲音與材質目錄
mount_vfs_model_path(current_mod_path .. "/Shapes")
mount_vfs_model_path(current_mod_path .. "/Cockpit/Shapes")
mount_vfs_liveries_path(current_mod_path .. "/Liveries")
mount_vfs_liveries_path(current_mod_path .. "/Cockpit/Liveries")
if mount_vfs_sound_path ~= nil then mount_vfs_sound_path(current_mod_path .. "/Sounds") end
mount_vfs_texture_path(current_mod_path .. "/Textures")
mount_vfs_texture_path(current_mod_path .. "/Textures/F-CK-1C.zip")

-- 載入機體註冊資料
dofile(current_mod_path .. "/F-CK-1C.lua")

-- baseline 不載入外部飛行模型
-- efm_min 註冊外部飛行模型
-- efm_full 註冊外部飛行模型並載入 FM/config.lua
local EFM_MODE = "efm_full"
log_info("FCK1C: entry.lua loaded, version=" .. tostring(FCK1C_VERSION) .. ", EFM_MODE=" .. tostring(EFM_MODE))

local cfg_path = current_mod_path .. "/FM/config.lua"
if EFM_MODE == "efm_min" or EFM_MODE == "efm_full" then

    -- 選擇 DCS 註冊用的 EFM DLL 與設定路徑
    log_info("FCK1C: EFM path active")
    if EFM_MODE == "efm_full" then dofile(cfg_path) end
    FM = FM or {}
    FM[1] = self_ID
    FM[2] = "F-CK-1C_EFM.dll"
    if EFM_MODE == "efm_full" then
        FM.config_path = cfg_path
    else
        FM.config_path = nil
    end
    FM.old = nil
    make_flyable("F-CK-1C", current_mod_path .. "/Cockpit/Scripts/", FM, current_mod_path .. "/comm.lua")
else
    make_flyable("F-CK-1C", current_mod_path .. "/Cockpit/Scripts/", nil, current_mod_path .. "/comm.lua")

    -- 依候選順序載入第一個可執行的視角設定
    local view_loaded = false
    local view_candidates = {
        current_mod_path .. "/Views.lua",
        current_mod_path .. "/baseline_original/F-CK-1C/Views.lua",
    }
    for _, view_path in ipairs(view_candidates) do
        local ok, err = pcall(dofile, view_path)
        if ok then
            view_loaded = true
            log_info("FCK1C: loaded view config: " .. tostring(view_path))
            break
        else
            log_info("FCK1C: view config not loaded from " .. tostring(view_path) .. " (" .. tostring(err) .. ")")
        end
    end

    -- 以機外與座艙視角資料註冊 baseline 視角
    if view_loaded and ViewSettings and SnapViews then
        make_view_settings("F-CK-1C", ViewSettings, SnapViews)
    else
        log_error("FCK1C: view settings missing, skip make_view_settings in baseline mode")
    end
end

plugin_done()

-- 確認完整模式的設定檔可由檔案系統讀取
if EFM_MODE == "efm_full" then
    if io and io.open then
        local f = io.open(cfg_path, "r")
        if f then
            f:close()
            log_info("FCK1C: config.lua found: " .. cfg_path)
        else
            log_error("FCK1C: config.lua NOT FOUND at: " .. cfg_path)
        end
    else
        log_info("FCK1C: io library unavailable in sandbox; skip config.lua file check")
    end
end
