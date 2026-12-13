dofile(LockOn_Options.common_script_path .. "devices_defs.lua")

indicator_type = indicator_types.COMMON
purposes = { render_purpose.SCREENSPACE_INSIDE_COCKPIT }
screenspace_scale = 4

-- 座艙除錯指示器的初始頁面與子頁配置
id_Page = {
    MAIN = 0,
}

id_pagesubset = {
    COMMON = 0,
}

page_subsets = {}
page_subsets[id_pagesubset.COMMON] = LockOn_Options.script_path .. "DebugIndicator/DebugIndicator_page.lua"

pages = {}
pages[id_Page.MAIN] = { id_pagesubset.COMMON }

init_pageID = id_Page.MAIN

need_to_be_closed = true
