local T = twins
local U = T.utils
local get, set = U.get, U.set
local M = {}
local DEPTH = 8
local SKIP = {morph_amount = true, scene_mode = true, lfo_pause = true, dry_mode = true, dry_mode2 = true}
local back, ahead, list = {}, {}, nil

local function capture()
  if not list then
    local slots = {}
    for _, ids in pairs(T.lfo.keys) do for i = 1, 16 do slots[ids[i]] = true end end
    list = {}
    for _, p in ipairs(params.params) do
      if p.id and U.capturable(p) and not (slots[p.id] or SKIP[p.id] or T.sys[p.id]) then list[#list + 1] = p end
    end
  end
  local s = {lfo = {}, amount = T.morph.amount, mode = get("scene_mode"), scenes = {T.morph.scenes[1], T.morph.scenes[2]}, temp = U.copy(T.morph.temp), arp = T.arp.snapshot()}
  for i = 1, #list do s[i] = list[i]:get() end
  for i = 1, 16 do s.lfo[i] = T.lfo.read(i) end
  return s
end

local function restore(s)
  T.control.stop()
  T.rand.stop()
  local paused = get("lfo_pause")
  set("lfo_pause", 1)
  for i = 1, 16 do T.lfo.off(i) end
  for i = 1, #list do list[i]:set(s[i]) end
  for i = 1, 16 do T.lfo.restore(i, s.lfo[i]) end
  set("lfo_pause", paused)
  T.morph.recall_state(s)
  T.arp.restore(s.arp)
  T.rand.recenter()
  U.rev = U.rev + 1
end

local function push(stack, s)
  if #stack >= DEPTH then table.remove(stack, 1) end
  stack[#stack + 1] = s
end

local function move(from, to, name)
  if #from == 0 then T.ui.popup("NOTHING TO " .. name) return end
  push(to, capture())
  restore(table.remove(from))
  T.ui.popup((name == "UNDO" and #back > 0) and "UNDO (" .. #back .. " LEFT)" or name)
end

function M.checkpoint()
  if T.loading then return end
  push(back, capture())
  ahead = {}
end
function M.undo() move(back, ahead, "UNDO") end
function M.redo() move(ahead, back, "REDO") end
function M.clear() back, ahead = {}, {} end

return M
