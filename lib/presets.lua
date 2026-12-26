local T = twins
local U = T.utils
local get, set, clamp, random, min = U.get, U.set, util.clamp, math.random, math.min
local P = {open = false}
local DIR = _path.data .. "twins"
local CHARS, MAX = " abcdefghijklmnopqrstuvwxyz_0123456789", 23
local BRIGHT, K3 = {1, 8, 15}, {"K3: Load", "K3: Edit", "K3: Save"}
local PRE, SUF = {"Post-", "Anti-", "Proto-", "Neo-", "Meta-", "Turbo-", "Quasi-"}, {"Mk2", "Deluxe", "Final", "v2", "Pro", "Lite", "II"}
local list, times, index, mode, moving, conf = {}, {}, 1, 1, false, nil
local defaults, words, loading, typing, level = {}, {}, nil, nil, nil

local function stop(c) if c then pcall(clock.cancel, c) end end
local function stop_typing() stop(typing) typing = nil end
local function path(name) return DIR .. "/" .. name .. ".lua" end
local function rtrim(s) return s:match("^(.-)%s*$") end
local function num(n) return n < 100 and string.format("%02d", n) or tostring(n) end
local function title(n, w) return num(n) .. " " .. w end
local function split(name) local n, w = name:match("^(%d+) (.+)$") return tonumber(n), w, n end
local function pad(s, n) return #s < n and s .. (" "):rep(n - #s) or s end
local function put(s, i, c) return s:sub(1, i - 1) .. c .. s:sub(i + 1) end
local function char_index(c) return c == " " and 1 or CHARS:find(c == "" and "a" or c:lower(), 1, true) or 2 end

local function word(file)
  local t = words[file]
  if not t then
    t = {}
    for l in io.lines(_path.code .. "twins/lib/" .. file .. ".txt") do t[#t + 1] = l end
    words[file] = t
  end
  return (t[random(#t)]:gsub("[%p%c%s]", ""))
end

local function random_name()
  local a, b, r = word("firstnames"), word("secondnames"), random()
  if r < 0.05 then a = PRE[random(#PRE)] .. a
  elseif r < 0.1 then b = PRE[random(#PRE)] .. b
  elseif r < 0.15 then b = b .. " " .. SUF[random(#SUF)] end
  return a .. " " .. b
end

function P.list()
  util.make_dir(DIR)
  local names, nums = {}, {}
  times = {}
  for line in (util.os_capture('stat -c "%n %Y" "' .. DIR .. '"/*.lua 2>/dev/null', true) or ""):gmatch("[^\n]+") do
    local name, t = line:match("([^/]+)%.lua (%d+)$")
    if name then names[#names + 1], times[name], nums[name] = name, tonumber(t), split(name) or 0 end
  end
  table.sort(names, function(a, b)
    if nums[a] ~= nums[b] then return nums[a] > nums[b] end
    if times[a] ~= times[b] then return times[a] > times[b] end
    return a < b
  end)
  return names
end

local function stored(p)
  local id = p.id
  return id and U.capturable(p) and id ~= "dry_mode" and id ~= "dry_mode2" and (id == "rev_kind" or not T.sys[id])
end

function P.record_defaults() for _, p in ipairs(params.params) do if stored(p) then defaults[p.id] = p:get() end end end

function P.serialize(t, indent)
  indent = indent or ""
  local out, sub = {"{\n"}, indent .. "  "
  for k, v in pairs(t) do
    out[#out + 1] = string.format("%s  [%s] = %s,\n", indent, type(k) == "string" and string.format("%q", k) or tostring(k),
      type(v) == "table" and P.serialize(v, sub) or type(v) == "string" and string.format("%q", v) or tostring(v))
  end
  out[#out + 1] = indent .. "}"
  return table.concat(out)
end

function P.save(name)
  local ok, err = pcall(function()
    if not name then
      local n = 0
      for _, v in ipairs(P.list()) do n = math.max(n, split(v) or 0) end
      name = title(n + 1, random_name())
    end
    local values = {["1sample"] = params:get("1sample"), ["2sample"] = params:get("2sample")}
    for _, p in ipairs(params.params) do if stored(p) then values[p.id] = p:get() end end
    local data = {name = name, timestamp = os.time(), version = 2, params = values, morph = T.morph.export(), morph_amount = get("morph_amount"),
      active_mode = T.mode, active_filter_mode = T.filter, clock = {clock_source = params:get("clock_source"), clock_tempo = params:get("clock_tempo")},
      lfo_phases = T.lfo.snapshot(), arp = T.arp.snapshot(), master_vol_diff = T.vol_diff}
    util.make_dir(DIR)
    local f = assert(io.open(path(name), "w"))
    f:write("return ", P.serialize(data))
    f:close()
    print("twins: saved " .. name)
  end)
  if not ok then print("twins: save failed: " .. tostring(err)) end
end

local function sample_ok(s) return s and s ~= "" and s ~= "-" and s ~= "none" and s ~= _path.audio and s ~= _path.tape and s ~= T.LIVE and util.file_exists(s) end

function P.read(name)
  local ok, d = pcall(loadfile(path(name)) or error)
  return ok and type(d) == "table" and d or nil
end

local function restore_level() if level then params:set("output_level", level) level = nil end end

local function set_all(values)
  local step = {{}, {}, {}}
  local all = {}
  for id, v in pairs(defaults) do if id ~= "rev_kind" then all[id] = v end end
  for id, v in pairs(values) do all[id] = v end
  if values.tape_mix == 2 and not values.tp_in then all.tp_in, all.tp_out = 8, -4 end
  for id, v in pairs(all) do
    local p = U.obj(id)
    if p and stored(p) and not id:match("^%dvolume$") and not id:match("^%dgranular_gain$") then
      local s = step[id:match("volume$") and 1 or id:match("^%d+lfo$") and 3 or 2]
      s[#s + 1] = {p, v}
    end
  end
  for i, s in ipairs(step) do
    for _, e in ipairs(s) do e[1]:set(e[2]) end
    if #s > 0 and i ~= 2 then clock.sleep(0.02) end
  end
end

local function rescale(t, target, offset, depth)
  local id = T.lfo.targets[t[target] or 1]
  if id == "1volume" or id == "2volume" then
    t[offset], t[depth] = min(((t[offset] or 0) + 1) * 40 / 38 - 1, 1), min((t[depth] or 0) * 40 / 38, 100)
  end
end

local function upgrade(d)
  if (d.version or 1) > 1 then return end
  for i = 1, 16 do rescale(d.params or {}, i .. "lfo_target", i .. "offset", i .. "lfo_depth") end
  for _, side in pairs(d.morph or d.scene_data or {}) do
    for _, s in pairs(side) do for _, e in pairs(type(s) == "table" and s.lfo_data or {}) do rescale(e, "target", "offset", "depth") end end
  end
end

function P.load(name)
  local d = P.read(name)
  if not d then print("twins: can't load " .. name) return end
  upgrade(d)
  stop(loading)
  level = level or params:get("output_level")
  params:set("output_level", -math.huge)
  set("1volume", -70) set("2volume", -70)
  T.loading = true
  local values = d.params or {}
  loading = clock.run(function()
    local ok, err = pcall(function()
      set("unload_all", 1)
      clock.sleep(0.1)
      for i = 1, 16 do T.lfo.off(i) end
      T.morph.import(d.morph or d.scene_data or {})
      if d.morph_amount then set("morph_amount", d.morph_amount) end
      for v = 1, 2 do
        local s = values[v .. "sample"]
        T.audio[v] = sample_ok(s) or false
        if T.audio[v] then params:set(v .. "sample", s) end
      end
      T.autopan()
      T.arp.restore(d.arp)
      set_all(values)
    end)
    T.tape.keep_limits()
    T.loading = false
    if not ok then print("twins: preset error: " .. tostring(err)) end
    T.lfo.recall(d.lfo_phases)
    for v = 1, 2 do for _, k in ipairs({"volume", "granular_gain"}) do set(v .. k, values[v .. k] or defaults[v .. k]) end end
    T.vol_diff = d.master_vol_diff or get("1volume") - get("2volume")
    clock.sleep(0.4)
    restore_level()
    for id, v in pairs(d.clock or {}) do if params.lookup[id] then params:set(id, v) end end
    loading = nil
    T.mode, T.filter = d.active_mode or T.mode, d.active_filter_mode or T.filter
    T.morph.restore_divisions()
    T.undo.clear()
    redraw()
  end)
end

function P.open_menu()
  list = P.list()
  if #list == 0 then T.ui.popup("NO PRESETS") return end
  index, mode, moving, conf, P.open = clamp(index, 1, #list), 1, false, nil, true
  return true
end

function P.close() stop_typing() P.open, conf, list = false, nil, {} end

local function numbers(skip)
  local used, top, free = {}, 0, {}
  for _, name in ipairs(list) do
    local n = split(name)
    if n and n ~= skip then used[n] = true top = math.max(top, n) end
  end
  for i = 1, top + 1 do if not used[i] then free[#free + 1] = i end end
  return free
end

local function rename(name)
  local n, w = split(name)
  n, w = n or 1, w or name
  local free, at = numbers(n), 1
  for i, v in ipairs(free) do if v == n then at = i end end
  return {kind = "rename", name = name, free = free, at = at, text = w, cur = 1, char = char_index(w:sub(1, 1)), erase = 0}
end

local function swap(a, b)
  local na, wa = split(list[a])
  local nb, wb = split(list[b])
  if not (na and nb) or na == nb then return false end
  local x, y, tmp = title(nb, wa), title(na, wb), DIR .. "/__twins_swap_tmp"
  os.rename(path(list[a]), tmp)
  os.rename(path(list[b]), path(y))
  os.rename(tmp, path(x))
  times[x], times[y] = times[list[a]], times[list[b]]
  list[a], list[b] = y, x
  return true
end

local function commit(c)
  if c.wait then c.text, c.wait = put(pad(c.text, c.cur), c.cur, c.wait), nil end
end

local function at_cursor(c) c.char = char_index(c.text:sub(c.cur, c.cur)) end
local function cursor_max(c) return math.min(#rtrim(c.text) + 2, MAX) end

local function type_later(c)
  stop_typing()
  typing = clock.run(function()
    clock.sleep(1)
    typing = nil
    if conf ~= c or not c.manual then return end
    commit(c)
    if c.cur < cursor_max(c) then
      c.cur = c.cur + 1
      c.text = pad(c.text, c.cur)
      at_cursor(c)
    end
    redraw()
  end)
end

local function edit(c, n, d)
  if n == 1 then
    c.erase = c.erase + math.abs(d)
    if c.erase < 3 then return end
    c.erase, c.wait = 0, nil
    stop_typing()
    if d < 0 and c.cur > 1 then
      c.cur = c.cur - 1
      c.text = c.text:sub(1, c.cur - 1) .. c.text:sub(c.cur + 1)
    elseif d > 0 and c.cur <= #c.text then
      c.text = c.text:sub(1, c.cur - 1) .. c.text:sub(c.cur + 1)
      c.cur = clamp(c.cur, 1, math.max(#c.text, 1))
    end
    at_cursor(c)
  elseif n == 2 then
    stop_typing()
    commit(c)
    local to = clamp(c.cur + d, 1, cursor_max(c))
    if to == c.cur then return end
    c.cur, c.text = to, pad(c.text, to)
    at_cursor(c)
    if c.text:sub(to, to) == " " then c.wait = " " type_later(c) end
  else
    local before = c.cur > 1 and c.text:sub(c.cur - 1, c.cur - 1) or " "
    local i = clamp(c.char + (d > 0 and 1 or -1), before == " " and 2 or 1, #CHARS)
    c.char = i
    local ch = CHARS:sub(i, i)
    if before == " " then ch = ch:upper() end
    if c.cur > #rtrim(c.text) then c.wait = ch type_later(c)
    else stop_typing() c.wait, c.text = nil, put(c.text, c.cur, ch) end
  end
end

function P.enc(n, d)
  if conf then
    if conf.kind ~= "rename" then return end
    if conf.manual then edit(conf, n, d)
    elseif n == 2 then conf.at = clamp(conf.at + d, 1, #conf.free)
    elseif n == 3 then conf.text = random_name() end
  elseif n == 1 then moving = d > 0
  elseif n == 3 then mode = clamp(mode + (d > 0 and 1 or -1), 1, 3)
  elseif moving then
    local to = index + (d > 0 and 1 or -1)
    if list[to] and swap(index, to) then index = to end
  else index = clamp(index + d, 1, #list) end
  redraw()
end

local function confirm()
  local c = conf
  conf = nil
  if c.kind == "delete" then
    os.remove(path(c.name))
    list = P.list()
    index, P.open = clamp(index, 1, math.max(#list, 1)), #list > 0
  elseif c.kind == "save" then
    P.save(c.name)
    if times[c.name] then os.execute("touch -m -d @" .. times[c.name] .. ' "' .. path(c.name) .. '"') end
    P.close()
  else
    stop_typing()
    commit(c)
    local name = title(c.free[c.at], rtrim(c.text))
    if name ~= c.name then os.rename(path(c.name), path(name)) end
    list, mode, index = P.list(), 1, 1
    for i, v in ipairs(list) do if v == name then index = i end end
  end
end

function P.key(n, z)
  if z ~= 1 then return end
  if n == 1 then P.close()
  elseif conf then
    if n == 3 then confirm()
    elseif conf.kind == "rename" then
      stop_typing()
      commit(conf)
      conf.manual, conf.text, conf.cur = not conf.manual, rtrim(conf.text), 1
      at_cursor(conf)
    else conf = nil end
  elseif n == 2 then conf = {kind = "delete", name = list[index]}
  elseif mode == 1 then
    local name = list[index]
    P.close()
    P.load(name)
  elseif mode == 2 then conf = rename(list[index])
  else conf = {kind = "save", name = list[index]} end
  redraw()
end

local function put_text(l, x, y, s, side)
  screen.level(l)
  screen.move(x, y)
  if side == "c" then screen.text_center(s) elseif side == "r" then screen.text_right(s) else screen.text(s) end
end

local function draw_rename(c)
  put_text(15, 64, 9, "RENAME", "c")
  put_text(3, 64, 17, c.manual and "manual mode" or "random mode", "c")
  local n = num(c.free[c.at])
  if c.manual then
    local s = pad(c.text, c.cur)
    local before, ch, after = s:sub(1, c.cur - 1), c.wait or s:sub(c.cur, c.cur), s:sub(c.cur + 1)
    local w = screen.text_extents
    local nw, bw, cw = w(n), w(before .. "|") - w("|"), math.max(w(ch), 4) + 2
    local x = 64 - (nw + w(rtrim(s)) + 6) // 2
    local cx = x + nw + 4 + bw
    put_text(4, x, 30, n)
    put_text(15, x + nw + 4, 30, before)
    screen.rect(cx, 24, cw, 8) screen.fill()
    put_text(0, cx + 1, 30, ch)
    put_text(15, cx + cw, 30, after)
  else put_text(15, 64, 30, n .. " " .. c.text, "c") end
  put_text(2, 64, 44, c.manual and "E1: del   E2: pos   E3: char" or "E2: number   E3: name", "c")
  put_text(3, 2, 64, "[K1]: Exit")
  put_text(3, 68, 64, "K2: Mode", "c")
  put_text(3, 126, 64, "K3: OK", "r")
end

function P.draw()
  screen.clear()
  if conf and conf.kind == "rename" then draw_rename(conf)
  elseif conf then
    put_text(15, 64, 12, conf.kind == "save" and "OVERWRITE PRESET?" or "DELETE PRESET?", "c")
    put_text(8, 64, 26, conf.name, "c")
    put_text(4, 64, 64, "K2: Cancel   K3: Confirm", "c")
  else
    put_text(15, 64, 6, "PRESET BROWSER", "c")
    local total = #list
    local count = math.min(5, total)
    local first = clamp(index - 2, 1, total - count + 1)
    for i = 1, count do
      local at, y = first + i - 1, 11 + i * 8
      local name, sel = list[at]:gsub("twins_", ""), at == index
      local _, w, n = split(name)
      if sel then put_text(15, 2, y, moving and "▶" or ">") end
      if n then put_text(sel and 15 or 1, 18, y, n, "r") end
      put_text(sel and 15 or n and 4 or 1, 22, y, w or name)
    end
    if first > 1 then put_text(2, 122, 19, "↑") end
    if first + count - 1 < total then put_text(2, 122, 51, "↓") end
    put_text(1, 2, 64, "[K1]: Exit")
    put_text(1, 50, 64, "K2: Del")
    put_text(BRIGHT[mode], 91, 64, K3[mode])
  end
  screen.update()
end

return P
