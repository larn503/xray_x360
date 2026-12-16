-- Drop event references only after net_destroy and the particle stop.
local function release_online_state(st, obj)
    local id = obj:id()
    for name, sub in pairs(st) do
        if type(sub) == "table" and rawget(sub, "scheme") == name and rawget(sub, "npc") and sub.npc:id() == id then
            if rawget(sub, "actions") then sub.actions = nil end
            if name == "ph_on_hit" or name == "ph_death" then sub.action = nil end
        end
    end
end
