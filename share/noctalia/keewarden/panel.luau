--!nonstrict
-- The panel under the key: a search field and the entries (favorites, last copied, the rest). Enter or a click on a row
-- copies the password; the buttons of a row copy the username, the password or the one-time code; right click has all of
-- them. Every copy closes the panel so it can be pasted at once.
local g = require("./common.luau")

local answer = nil          -- what KeeWarden said last
local query = ""
local selected = 1
local message = nil
local asked = 0             -- number of the newest question, older answers are dropped
local opened = 0
local copies = 0
local render

local WIDTH_ROW, HEIGHT_MAX = 46, 500
local GLYPHS = {
    ["credit-card"] = "credit-card", ["bank-account"] = "building-bank", ["secure-note"] = "note",
    ["wifi"] = "wifi", ["identity"] = "id", ["ssh-key"] = "terminal-2",
}
local SECTIONS = { favorites = "Favorites", recent = "Copied last", all = "All entries" }

local function entries()
    return answer and answer.entries or {}
end

local function ask()
    asked += 1
    local mine = asked
    g.call("List", { query }, function(value)
        if mine ~= asked then return end
        answer = value
        selected = math.clamp(selected, 1, math.max(1, #entries()))
        render()
    end)
end

local function copied(value)
    if value and value.ok then
        copies += 1
        noctalia.state.set(g.COPIED, { n = copies })
        panel.close()
        return
    end
    message = value and value.text or "KeeWarden does not answer."
    render()
end

local function copy(entry, what)
    g.call("Copy", { entry.id, what }, copied)
end

-- ----- pieces -----
local function iconButton(key, glyph, tooltip, onClick)
    return ui.button({ key = key, glyph = glyph, tooltip = tooltip, variant = "ghost", controlSize = "sm", onClick = onClick })
end

local function showMenu(entry)
    if panel.openContextMenu == nil then return end
    local items = {}
    if entry.username ~= "" then table.insert(items, { id = "username", label = "Copy Username" }) end
    table.insert(items, { id = "password", label = GLYPHS[entry.type] and "Copy" or "Copy Password" })
    if entry.totp then table.insert(items, { id = "totp", label = "Copy One-Time Code" }) end
    table.insert(items, { kind = "separator" })
    table.insert(items, { id = "open", label = "Show in KeeWarden" })
    panel.openContextMenu({ onActivate = "onEntryMenu", context = entry.id, items = items })
end

function onEntryMenu(action, id)
    if action == "open" then
        panel.close()
        g.open(id)
    else
        g.call("Copy", { id, action }, copied)
    end
end

local function row(entry, index)
    local isSelected = index == selected
    local buttons = {}
    if entry.username ~= "" then
        table.insert(buttons, iconButton("u-" .. entry.id, "user", "Copy username", function() copy(entry, "username") end))
    end
    table.insert(buttons, iconButton("p-" .. entry.id, GLYPHS[entry.type] and "copy" or "key", GLYPHS[entry.type] and "Copy" or "Copy password", function() copy(entry, "password") end))
    if entry.totp then
        table.insert(buttons, iconButton("t-" .. entry.id, "clock", "Copy one-time code", function() copy(entry, "totp") end))
    end
    local texts = { ui.label({ text = entry.title ~= "" and entry.title or "(No title)", maxLines = 1 }) }
    if entry.detail ~= "" then
        table.insert(texts, ui.label({ text = entry.detail, maxLines = 1, fontSize = 11, color = "on_surface_variant" }))
    end
    return ui.row({
        key = "e-" .. entry.id, gap = 10, align = "center", padding = 6, radius = 10, minHeight = WIDTH_ROW,
        fill = isSelected and "primary/0.16" or "on_surface/0",
        onClick = function() copy(entry, "password") end,
        onRightClick = function() showMenu(entry) end,
    }, {
        ui.glyph({ name = GLYPHS[entry.type] or "world", size = 18, color = isSelected and "primary" or "on_surface_variant" }),
        ui.column({ key = "x-" .. entry.id, gap = 0, flexGrow = 1 }, texts),
        ui.row({ key = "b-" .. entry.id, gap = 0, align = "center" }, buttons),
    })
end

local function header(st, unlocked)
    local items = {
        ui.glyph({ name = unlocked and "lock-open" or "lock", size = 16, color = "on_surface_variant" }),
        ui.label({ text = st.vault ~= "" and st.vault or "KeeWarden", fontWeight = "bold", flexGrow = 1, maxLines = 1 }),
    }
    if st.running then
        table.insert(items, iconButton("new", "wand", "Copy a new password", function() g.call("Generate", {}, copied) end))
    end
    if unlocked then
        table.insert(items, iconButton("lock", "lock", "Lock the vault", function()
            panel.close()
            g.call("Lock", {})
        end))
    end
    table.insert(items, iconButton("open", "external-link", "Open KeeWarden", function()
        panel.close()
        g.open()
    end))
    return ui.row({ key = "header", gap = 6, align = "center" }, items)
end

-- a line of text and the one button that helps
local function notice(text, label, onClick)
    return ui.column({ key = "notice", gap = 12, align = "center", padding = 16 }, {
        ui.label({ text = text, color = "on_surface_variant" }),
        ui.button({ key = "do", text = label, variant = "primary", onClick = onClick }),
    })
end

local function setHeight(h)
    if panel.setHeight then panel.setHeight(math.min(HEIGHT_MAX, h)) end
end

render = function()
    local st = g.state()
    if st == nil then
        panel.close()
        return
    end
    local unlocked = st.running and answer ~= nil and answer.unlocked
    local children = { header(st, unlocked) }
    if not st.running or answer == nil then
        table.insert(children, notice("KeeWarden is not running.", "Start KeeWarden", function()
            panel.close()
            g.open()
        end))
        setHeight(180)
    elseif not unlocked then
        table.insert(children, notice("The vault is locked.", "Unlock…", function()
            panel.close()
            g.call("Unlock", {})
        end))
        setHeight(180)
    else
        table.insert(children, ui.input({
            key = "search-" .. opened, placeholder = "Search the vault", focus = true,
            onChange = function(value)
                query = value
                selected = 1
                message = nil
                ask()
            end,
            onSubmit = function()
                local entry = entries()[selected]
                if entry then copy(entry, "password") end
            end,
        }))
        local rows, last, tall = {}, nil, 0
        for i, entry in ipairs(entries()) do
            if entry.section ~= last and SECTIONS[entry.section] then
                if last then
                    table.insert(rows, ui.spacer({ key = "g-" .. entry.section, height = 6 }))
                    tall += 8
                end
                table.insert(rows, ui.label({ key = "s-" .. entry.section, text = SECTIONS[entry.section], fontSize = 11, color = "on_surface_variant" }))
                tall += 22
            end
            last = entry.section
            table.insert(rows, row(entry, i))
            tall += WIDTH_ROW + 2
        end
        if #rows == 0 then
            local text = answer.busy and "The vault is being saved." or (query ~= "" and "Nothing found." or "The vault is empty.")
            table.insert(rows, ui.label({ key = "none", text = text, color = "on_surface_variant" }))
            tall = 40
        elseif (answer.more or 0) > 0 then
            table.insert(rows, ui.label({ key = "more", text = `{answer.more} more, type to find them`, fontSize = 11, color = "on_surface_variant" }))
            tall += 22
        end
        local current = entries()[selected]
        table.insert(children, ui.scroll({ key = "list", flexGrow = 1, gap = 2, revealKey = current and "e-" .. current.id or nil }, rows))
        setHeight(150 + tall)
    end
    if message then table.insert(children, ui.label({ key = "message", text = message, color = "error" })) end
    panel.render(ui.column({ gap = 10, padding = 12, align = "stretch", flexGrow = 1 }, children))
end

function onKey(chord, pressed)
    if not pressed or #entries() == 0 then return end
    if chord == "up" or chord == "down" then
        selected = (selected - 1 + (chord == "down" and 1 or -1)) % #entries() + 1
        render()
    end
end

function onOpen()
    opened += 1
    query, selected, message = "", 1, nil
    ask()
end

-- names do not stay behind while nobody looks
function onClose()
    asked += 1
    answer, query = nil, ""
end
