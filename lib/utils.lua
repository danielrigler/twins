local U = {rev = 0, slow = 0}
local random = math.random

local objs, vals = {}, {}
function U.obj(id)
  local o = objs[id]
  if o == nil then
    local i = params.lookup[id]
    o = i and params.params[i]
    if not o then return nil end
    objs[id] = o
  end
  return o
end
local obj = U.obj

function U.get(id)
  local o = objs[id] or obj(id)
  if not o then return nil end
  local r = o.raw or o.value or o.selected
  if r == nil then return o:get() end
  local c = vals[id]
  if not c then c = {} vals[id] = c end
  if c[1] ~= r then c[1], c[2] = r, o:get() end
  return c[2]
end

function U.set(id, v, silent)
  local o = objs[id] or obj(id)
  if o and v ~= nil then o:set(v, silent) end
end

local lock_ids = {{}, {}}
function U.locked(track, name)
  local id
  if name == "eq_tilt" or name == "eq" then id = "lock_eq"
  else
    local t = lock_ids[track]
    id = t[name]
    if not id then id = track .. "lock_" .. name t[name] = id end
  end
  local o = obj(id)
  return o ~= nil and o:get() == 2
end

local SKIP = {[0] = true, [4] = true, [6] = true, [7] = true, [8] = true}
function U.capturable(p) return not SKIP[p.t] and (not p.behavior or p.behavior == "toggle") end

local running = {}
function U.start(m) running[m] = true m:start() end
function U.stop(m)
  if m and running[m] then
    running[m] = nil
    pcall(m.stop, m)
    m.event = nil
  end
end

function U.copy(t)
  if type(t) ~= "table" then return t end
  local c = {}
  for k, v in pairs(t) do c[k] = type(v) == "table" and U.copy(v) or v end
  return c
end

function U.clear(t) for k in pairs(t) do t[k] = nil end return t end
function U.rnd(a, b) return a + random() * (b - a) end
function U.pans(both) if both then return -25, 25 end return 0, 0 end

local flip = {}
function U.mirror(id)
  local m = flip[id]
  if not m then m = id:gsub("^%d", {["1"] = "2", ["2"] = "1"}) flip[id] = m end
  return m
end

function U.watch(slow_free)
  for _, p in ipairs(params.params) do
    local b = p.bang
    if b then
      if slow_free[p.id] then p.bang = function(o) U.rev = U.rev + 1 return b(o) end
      else p.bang = function(o) U.rev, U.slow = U.rev + 1, U.slow + 1 return b(o) end end
    end
  end
end

function U.menu_rebuild() if _menu and type(_menu.rebuild_params) == "function" then _menu.rebuild_params() end end
function U.menu_close() if _menu and type(_menu.set_mode) == "function" then _menu.set_mode(false) end end
function U.menu_up() return _menu ~= nil and _menu.mode == true end

return U
