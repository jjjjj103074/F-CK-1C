dofile(LockOn_Options.script_path .. "HMCS/HMCS_VR_definitions.lua")

local hmcs_color = MakeMaterial(nil, { 80, 255, 120, 220 })
local line_width = 0.6
local text_size = { 8.0, 8.0, 0.0, 0.0 }
local hmcs_root_name = "hmcs_vr_root"

-- 只在 HMCS 啟用且選擇 VR 模式時顯示投影符號
local hmcs_root = CreateElement("ceSimple")
hmcs_root.name = hmcs_root_name
hmcs_root.parent_element = "hmcs_vr_tfov"
hmcs_root.element_params = { "HMCS_ENABLED", "HMCS_DISPLAY_MODE" }
hmcs_root.controllers = {
    { "parameter_in_range", 0, 0.9, 1.1 },
    { "parameter_in_range", 1, 0.9, 1.1 },
}
Add(hmcs_root)

-- 套用 VR 裁切與準直設定並註冊顯示元素
local function AddElement(object)
    if object.parent_element == nil then object.parent_element = hmcs_root_name end
    object.h_clip_relation = h_clip_relations.COMPARE
    object.level = HMCS_VR_DEFAULT_LEVEL
    object.collimated = true
    object.use_mipfilter = true
    Add(object)
end

-- 依位置 長度 半寬及旋轉角度註冊線段並回傳元素
local function add_line(name, pos, length, width, rotation_deg)
    local elem = CreateElement("ceMeshPoly")
    elem.name = name
    elem.primitivetype = "triangles"
    elem.material = hmcs_color

    -- 沿局部 X 軸建立矩形線段
    elem.vertices = {
        { 0.0, -width },
        { 0.0, width },
        { length, width },
        { length, -width },
    }
    elem.indices = default_box_indices

    -- 定位線段並套用指定方向
    elem.init_pos = { pos[1], pos[2], 0.0 }
    if rotation_deg ~= nil then elem.init_rot = { rotation_deg, 0.0, 0.0 } end
    AddElement(elem)
    return elem
end

-- 在指定位置註冊置中文字並回傳元素
local function add_text(name, value, pos)
    local elem = CreateElement("ceStringPoly")
    elem.name = name
    elem.material = "font_hmcs_small"
    elem.alignment = "CenterCenter"
    elem.stringdefs = text_size
    elem.init_pos = { pos[1], pos[2], 0.0 }
    elem.value = value
    AddElement(elem)
    return elem
end

-- 建立 VR HMCS 的中央十字準線
add_line("hmcs_vr_reticle_h", { -4.0, 0.0 }, 8.0, line_width, 0)
add_line("hmcs_vr_reticle_v", { 0.0, -4.0 }, 8.0, line_width, 90)
