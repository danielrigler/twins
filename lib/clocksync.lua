local T = twins
local U = T.utils
local get, set, obj, clamp, log, abs, max = U.get, U.set, U.obj, util.clamp, math.log, math.abs, math.max
local C = {LABELS = {}}
local BEATS, LOG, N = {}, {}, 0
for name, beats in ("8 bar=32;7 bar=28;6 bar=24;5 bar=20;4 bar=16;3 bar=12;2 bar=8;1 bar.=6;1 bar=4;1/2.=3;1/2=2;1/4.=1.5;1/4=1;1/8.=.75;1/8=.5;1/16.=.375;1/16=.25;1/32.=.1875;1/32=.125;1/64=.0625;1/128=.03125"):gmatch("([^=;]+)=([^;]+)") do
  N = N + 1
  C.LABELS[N], BEATS[N], LOG[N] = name, tonumber(beats), log(tonumber(beats))
end
local LO, HI = 11, 19
local LFO_LO, LFO_HI, LFO_RAND = 5, 17, 11
local DIV = {"clock_lfo_div", "clock_lfo_div2"}
local on, idx, ref, scale, sync_co, repeat_co = false, {15, 13}, nil, 1, nil, nil

local function bps() return (clock.get_tempo() or 120) / 60 end

function C.synced() return on end
function C.repeating() return get("clock_reseek") == 2 end
function C.speed_scale() return scale end
function C.index(v) return idx[v] end
function C.label(v) return C.LABELS[idx[v]] end
function C.norm_of(i) return clamp((i - LO) / (HI - LO), 0, 1) end
function C.norm(v) return C.norm_of(idx[v]) end
function C.density(v) if on then return clamp(bps() / BEATS[idx[v]], 0.1, 250) end end

local function speed()
  obj("1speed"):bang()
  obj("2speed"):bang()
end

local function push()
  if not on then return end
  local t = bps()
  T.lfo.set_clock(t / BEATS[get(DIV[1])], t / BEATS[get(DIV[get("symmetry") == 1 and 1 or 2])])
  T.synced_density(1, C.density(1))
  T.synced_density(2, C.density(2))
  set("delay_time", clamp(BEATS[get("clock_sync_delay_div")] / t, 0.02, 5))
  local h = BEATS[get("clock_sync_halo_div")] / t
  while h > 2 do h = h * 0.5 end
  set("halo_time", max(h, 0.05))
  local s = t / ref
  if abs(s - scale) > 1e-6 then scale = s speed() end
end

function C.set_index(v, i)
  i = clamp(i, 1, N)
  if on and i ~= idx[v] then idx[v] = i push() end
end

function C.set_norm(v, n) C.set_index(v, clamp((LO + n * (HI - LO) + 0.5) // 1, LO, HI)) end

function C.step(v, d, both)
  idx[v] = clamp(idx[v] + d, 1, N)
  if both then idx[3 - v] = clamp(idx[3 - v] + d, 1, N) end
  push()
end

function C.step_lfo(v, d, both)
  for t = 1, 2 do if t == v or both then set(DIV[t], clamp(get(DIV[t]) + d, LFO_LO, LFO_HI)) end end
end

function C.randomize(v, both)
  local i = math.random(LO, HI)
  idx[v] = i
  if both then idx[3 - v] = i end
  push()
end

function C.randomize_lfo(v, both)
  local i = math.random(LFO_LO, LFO_RAND)
  for t = 1, 2 do if t == v or both then set(DIV[t], i) end end
end

function C.nearest(hz)
  if not on or not hz or hz <= 0 then return nil end
  local want, best, dist = log(bps()) - log(clamp(hz, 0.1, 250)), 1, math.huge
  for i = 1, N do
    local d = abs(LOG[i] - want)
    if d < dist then best, dist = i, d end
  end
  return best
end

local function stop(co) if co then clock.cancel(co) end end

local function every(div, fn)
  return clock.run(function() while true do clock.sync(BEATS[get(div)]) fn() end end)
end

local function reseek()
  stop(repeat_co)
  repeat_co = C.repeating() and every("clock_reseek_div", function() engine.reseek(1) engine.reseek(2) end) or nil
end

local function enable(v)
  on = v == 2
  if on then
    ref, scale = bps(), 1
    T.lfo.set_sine(true, "clock")
    sync_co = sync_co or clock.run(function() while true do clock.sync(1) push() end end)
    push()
  else
    stop(sync_co)
    sync_co = nil
    T.lfo.set_clock(nil)
    T.lfo.set_sine(false, "clock")
    T.synced_density(1, get("1density"))
    T.synced_density(2, get("2density"))
    if scale ~= 1 then scale = 1 speed() end
  end
end

function C.add_params()
  local L = C.LABELS
  local function opt(id, name, list, def, f) params:add_option(id, name, list, def) params:set_action(id, f) end
  opt("clock_sync", "Clock Sync", {"OFF", "ON"}, 1, enable)
  opt(DIV[1], "LFO Division 1", L, 9, push)
  opt(DIV[2], "LFO Division 2", L, 9, push)
  opt("clock_sync_delay_div", "Delay Division", L, 13, push)
  opt("clock_sync_halo_div", "Halo Division", L, 13, push)
  opt("clock_reseek", "Beat Repeat", {"OFF", "ON"}, 1, function(v)
    if v == 2 and not T.loading then T.lfo.clear(1, "seek") T.lfo.clear(2, "seek") end
    reseek()
  end)
  opt("clock_reseek_div", "Repeat Division", L, 9, reseek)
end

function C.cleanup()
  stop(sync_co)
  stop(repeat_co)
  sync_co, repeat_co = nil, nil
end

return C
