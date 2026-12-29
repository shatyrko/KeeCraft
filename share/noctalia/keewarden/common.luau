--!nonstrict
-- Shared by the bar icon and the panel: the state KeeWarden writes, and calls to it over the session bus.
local M = {}

M.PANEL = "shatyrko/keewarden:menu"
M.COPIED = "keewarden.copied"
M.STARTED = "keewarden.started"

local home = noctalia.getenv("XDG_STATE_HOME")
if home == nil or home == "" then home = noctalia.expandPath("~/.local/state") end
M.FILE = home .. "/keewarden-bar.json"

local function decode(text)
    local ok, value = pcall(noctalia.json.decode, text or "")
    if ok and type(value) == "table" then return value end
    return nil
end

-- nil while the widget is switched off in KeeWarden
function M.state()
    if not noctalia.fileExists(M.FILE) then return nil end
    return decode(noctalia.readFile(M.FILE))
end

-- done(answer): the decoded answer, or nil when KeeWarden is not there
function M.call(method, args, done)
    local st = M.state()
    if st == nil or not st.running then
        if done then done(nil) end
        return
    end
    local argv = { "busctl", "--user", "--json=short", "--", "call", st.service, "/Bar", "org.keewarden.Bar", method }
    if #args > 0 then table.insert(argv, string.rep("s", #args)) end
    for _, a in ipairs(args) do table.insert(argv, a) end
    noctalia.runAsync(argv, function(result)
        if done == nil then return end
        if result.exitCode ~= 0 then
            done(nil)
            return
        end
        local reply = decode(result.stdout)
        done(reply and type(reply.data) == "table" and decode(reply.data[1]) or {})
    end, 5000)
end

-- opens KeeWarden, also when it is not running
function M.open(id)
    M.call("Open", { id or "" }, function(answer)
        local st = M.state()
        if answer == nil and st and type(st.command) == "table" and #st.command > 0 then
            local argv = { "setsid", "-f" }
            for _, a in ipairs(st.command) do table.insert(argv, a) end
            noctalia.runAsync(argv)
            noctalia.state.set(M.STARTED, true)
        end
    end)
end

return M
