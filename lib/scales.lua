local music = require("musicutil")
local S = {}
local arrays, steps, snaps = {}, {}, {}
local ALIAS = {["major pent."] = "major pentatonic", ["minor pent."] = "minor pentatonic"}
local floor = math.floor

local function array(name)
  if not name or name == "OFF" then return nil end
  local a = arrays[name]
  if not a then a = music.generate_scale_of_length(12, ALIAS[name] or name, 97) arrays[name] = a end
  return a
end

function S.intervals(name)
  if not name or name == "OFF" then return nil end
  local v = steps[name]
  if not v then
    local ok, r = pcall(music.generate_scale, 0, ALIAS[name] or name, 1)
    v = ok and r or music.generate_scale(0, "major", 1)
    steps[name] = v
  end
  return v
end

function S.quantize(v, name)
  local a = array(name)
  if not a then return v end
  local lut = snaps[name]
  if not lut then lut = {} snaps[name] = lut end
  local k = floor((60 + v) * 4 + 0.5)
  local o = lut[k]
  if not o then o = music.snap_note_to_array(k * 0.25, a) - 60 lut[k] = o end
  return o
end

function S.step(v, name, dir)
  local a = array(name)
  if not a then return v + dir end
  local note = music.snap_note_to_array(60 + v, a)
  for i = 1, #a do
    if a[i] == note then return a[util.clamp(i + (dir > 0 and 1 or -1), 1, #a)] - 60 end
  end
  return v
end

return S
