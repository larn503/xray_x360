-- Xbox 360. Called after the final scheme event inside net_destroy.
local function release_online_state(st, npc)
    local mgr = st.state_mgr
    if mgr then
        if mgr.planner then mgr.planner:clear() end
        if mgr.animation and rawequal(mgr.animation.mgr, mgr) then
            npc:set_callback(callback.script_animation, nil)
            mgr.animation.mgr = nil
        end
    end

    -- move_mgr -> callback -> patrol action -> move_mgr.
    if st.move_mgr then st.move_mgr.move_cb_info = nil end

    -- Only per-owner records created by xr_logic.assign_storage_and_bind.
    local id = npc:id()
    for name, sub in pairs(st) do
        if type(sub) == "table" and rawget(sub, "scheme") == name and rawget(sub, "npc") and sub.npc:id() == id then
            if rawget(sub, "actions") then sub.actions = nil end
            if name == "guide" or name == "robbers" or name == "hit" or
               name == "use" or name == "combat_ignore" then
                sub.action = nil
            end
            if name == "abuse" then sub.abuse_manager = nil end
            if name == "meet" then sub.meet_manager = nil end
            if name == "wounded" then sub.wound_manager = nil end
        end
    end
end
