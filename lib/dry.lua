local T = twins
local U = T.utils
local get, set = U.get, U.set
local D = {direct = false}
local VOICE = {granular_gain = 0, speed = 1, eq_low_gain = 0, eq_mid_gain = 0, eq_high_gain = 0, eq_tilt = 0, cutoff = 20000, hpf = 20, lpf_gain = 0, pan = 0}
local LFOS = {speed = true, seek = true, pan = true, volume = true, cutoff = true, hpf = true}
local FX = {glitch_mix = 0, clock_sync = 1, arp_on = 1}
for _, g in ipairs(T.fx.groups) do for id, v in pairs(g.clear) do if not id:match("^%d") then FX[id] = v end end end
local full, part

local function stop_lfos(v, keep)
  for i = 1, 16 do
    local t = T.lfo.info[T.lfo.targets[get(T.lfo.keys.target[i])]]
    if t and t.track == v and LFOS[t.name] then
      if keep then keep[i] = T.lfo.read(i) end
      T.lfo.off(i)
    end
  end
end

local function apply(t) for id, v in pairs(t) do set(id, v) end end
local function voice(v) for k, x in pairs(VOICE) do set(v .. k, x) end end

function D.reset(v1, v2, fx)
  if v1 then stop_lfos(1) voice(1) end
  if v2 then stop_lfos(2) voice(2) end
  if fx then for id, v in pairs(FX) do if id ~= "reverb_mix" then set(id, v) end end end
end

function D.all(on)
  if on == (full ~= nil) then return end
  if on then
    local lfos = {}
    full = {values = {}, lfos = lfos}
    for v = 1, 2 do
      for k in pairs(VOICE) do full.values[v .. k] = get(v .. k) end
      full.values[v .. "seek"] = get(v .. "seek")
    end
    for id in pairs(FX) do full.values[id] = get(id) end
    stop_lfos(1, lfos) stop_lfos(2, lfos)
    apply(FX)
    voice(1) voice(2)
  else
    local s = full
    full = nil
    apply(s.values)
    local paused = get("lfo_pause")
    set("lfo_pause", 1)
    for i, d in pairs(s.lfos) do T.lfo.restore(i, d) end
    set("lfo_pause", paused)
  end
end

function D.voices(on)
  if on == (part ~= nil) then return end
  D.direct = on
  if on then
    part = {}
    for v = 1, 2 do
      for _, k in ipairs({"granular_gain", "speed"}) do part[v .. k] = get(v .. k) set(v .. k, VOICE[k]) end
    end
  else
    local s = part
    part = nil
    apply(s)
  end
  U.obj("1speed"):bang()
  U.obj("2speed"):bang()
end

return D
