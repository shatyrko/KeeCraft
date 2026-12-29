--!nonstrict
-- Bar icon: a key, dim while the vault is locked, crossed out while KeeWarden is not running, a check mark for a moment
-- after something was copied. Click: the panel. Right click: open KeeWarden. Middle click: lock the vault, or unlock it.
local g = require("./common.luau")

local shown = nil
local checkTicks = 0
local waitTicks = 0         -- KeeWarden was started from here: ask for the password as soon as it is up

local function show()
    local st = g.state()
    local running = st ~= nil and st.running
    local unlocked = running and st.unlocked
    local glyph = checkTicks > 0 and "check" or (running and "key" or "key-off")
    local look = st == nil and "off" or glyph .. tostring(unlocked) .. tostring(st.vault)
    if look == shown then return end
    shown = look
    barWidget.setVisible(st ~= nil)
    if st == nil then return end
    barWidget.setGlyph(glyph)
    barWidget.setGlyphColor(checkTicks > 0 and "primary" or (unlocked and "on_surface" or "on_surface_variant/0.7"))
    local name = st.vault ~= "" and st.vault or "KeeWarden"
    barWidget.setTooltip(not running and "KeeWarden is not running" or (unlocked and name or name .. ", locked"))
end

function update()
    if checkTicks > 0 then checkTicks -= 1 end
    if waitTicks > 0 then
        waitTicks -= 1
        g.call("Unlock", {}, function(answer)
            if answer then waitTicks = 0 end
        end)
    end
    show()
end

function onClick()
    noctalia.togglePanel(g.PANEL)
end

function onRightClick()
    g.open()
end

function onMiddleClick()
    local st = g.state()
    if st then g.call(st.unlocked and "Lock" or "Unlock", {}, function() show() end) end
end

noctalia.state.watch(g.COPIED, function(value)
    if value == nil then return end
    checkTicks = 2
    show()
end)
noctalia.state.watch(g.STARTED, function(value)
    if not value then return end
    noctalia.state.set(g.STARTED, false)
    waitTicks = 20
end)
noctalia.setUpdateInterval(1000)
show()
