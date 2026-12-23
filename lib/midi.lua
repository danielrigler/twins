local T = twins
local U = T.utils
local get, set, clamp = U.get, U.set, util.clamp
local M = {}
local SNAP = 0.002
local CC = {nil, "morph_amount", "reverb_mix", "delay_mix"}
local PITCH = {"1pitch", "2pitch"}
local IGNORE = {[0xF1] = true, [0xF8] = true, [0xF9] = true, [0xFD] = true, [0xFE] = true}
local dev, para, last = nil, false, 2
local tune, gate, note, applied, retrig = {false, false}, {false, false}, {}, {0, 0}, {}
local held = {}
local chan, bend, bend_range, bends = 0, 0, 2, {1, 1}

local function apply_bend()
  for v = 1, 2 do
    local r = tune[v] and 2 ^ (bend / 12) or 1
    if r ~= bends[v] then
      bends[v] = r
      if not T.loading then U.obj(PITCH[v]):bang() end
    end
  end
end

local function envelope(v, release) engine.key_ad(v, get("midi_attack"), release or get("midi_decay")) end
function M.push_ad() envelope(1) envelope(2) end

local function drop(n) for i = 1, #held do if held[i].note == n then table.remove(held, i) return end end end
local function hold(n, vel)
  drop(n)
  local e = {note = n, vel = vel}
  held[#held + 1] = e
  return e
end

local function cancel(v) if retrig[v] then clock.cancel(retrig[v]) retrig[v] = nil end end

local function strike(v, amp)
  if gate[v] then envelope(v) end
  engine.vel_amp(v, amp)
  if gate[v] then engine.key_gate(v, 1) end
  engine.key_grain(v)
end

local function play(v, e)
  if not e then
    if not note[v] then return end
    note[v], T.held[v] = nil, false
    if gate[v] then cancel(v) M.push_ad() engine.key_gate(v, 0) end
    return
  end
  if note[v] == e.note then return end
  local fresh = not note[v]
  if tune[v] then
    local base = get(PITCH[v]) - applied[v]
    T.control.play_pitch(v, base + e.note - 60)
    applied[v] = get(PITCH[v]) - base
  end
  note[v], T.flash[v], T.held[v] = e.note, 1, true
  local amp = get("midi_velocity") == 2 and clamp((e.vel or 127) / 127, 0, 1) or 1
  cancel(v)
  if not (gate[v] and fresh) then strike(v, amp) return end
  engine.key_ad(v, get("midi_attack"), SNAP)
  engine.key_gate(v, 0)
  retrig[v] = clock.run(function()
    clock.sleep(SNAP + 0.001)
    retrig[v] = nil
    strike(v, amp)
  end)
end

local function solo()
  local a, b = T.loaded(1), T.loaded(2)
  return a and not b and 1 or b and not a and 2 or nil
end

local function alloc()
  local s = solo()
  if not s then
    s = 3 - last
    if note[s] then s = 3 - s end
  end
  last = s
  return s
end

local function unison()
  local e = held[#held]
  for v = 1, 2 do if tune[v] or gate[v] then play(v, e) end end
end

local function note_on(n, vel)
  local e = hold(n, vel)
  if para then play(alloc(), e) else unison() end
end

local function note_off(n)
  drop(n)
  if not para then return unison() end
  local v = note[1] == n and 1 or note[2] == n and 2
  if not v then return end
  for i = #held, 1, -1 do
    local h = held[i]
    if h.note ~= note[1] and h.note ~= note[2] then last = v play(v, h) return end
  end
  play(v, nil)
end

function M.refresh()
  local mode, open = get("midi_voice_mode"), get("midi_gate") ~= 2
  para = mode == 2
  for v = 1, 2 do
    local own = mode == v + 2
    tune[v] = mode < 3 or own
    gate[v] = own or open
  end
  apply_bend()
  for v = 1, 2 do
    cancel(v)
    engine.key_hold(v, gate[v] and 0 or 1)
    envelope(v, gate[v] and SNAP or nil)
    engine.key_gate(v, gate[v] and 0 or 1)
    note[v] = nil
  end
  last = 2
  if para then
    local s, n = solo(), #held
    for i = n, s and n or n - 1, -1 do if held[i] then play(alloc(), held[i]) end end
  else unison() end
end

local function event(data)
  if IGNORE[data[1]] then return end
  local d = midi.to_msg(data)
  if not d or (chan > 0 and d.ch and d.ch ~= chan) then return end
  local t = d.type
  if t == "note_on" and (d.vel or 0) > 0 then note_on(d.note, d.vel)
  elseif t == "note_on" or t == "note_off" then note_off(d.note)
  elseif t == "cc" and d.cc == 1 then
    local id = CC[get("midi_cc1_dest")]
    if not id or (id == "morph_amount" and get("scene_mode") ~= 2) then return end
    local r = params:get_range(id)
    set(id, (util.linlin(0, 127, r[1], r[2], d.val or 0) + 0.5) // 1)
  elseif t == "pitchbend" then
    bend = ((d.val or 8192) - 8192) / 8192 * bend_range
    apply_bend()
  elseif t == "start" or t == "stop" or t == "continue" then T.transport(t) end
end

function M.bend(v) return bends[v] end
function M.set_bend_range(r) bend_range, bend = r, 0 apply_bend() end
function M.set_channel(c) chan = c end
function M.set_device(n)
  if dev then dev.event = nil end
  dev = midi.connect(n)
  dev.event = event
end

function M.cleanup() if dev then dev.event = nil end end

return M
