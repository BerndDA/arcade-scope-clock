-- ufo: A flying saucer beams up a numeral and then the minute hand, which is longer than it thought
local x, y, tilt = -1.5, 0.78, 0
local beam, prey, away = 0, 10, nil
local HULL = {-22,0, -12,5, 12,5, 22,0, 12,-4, -12,-4, -22,0}
local U = 0.0075
local gone, pulls, snapped

local function above(h)                          -- the place over a hand's tip
  local a = angle(h)
  return clamp(sin(a) * 0.5, -0.45, 0.45)
end

function update(dt)
  local hx, hy = home(prey)
  tilt = 0
  if t < 1.6 then x = -1.5 + (hx + 1.5) * smooth(t / 1.6)
  elseif t < 4 then                              -- the 10 floats up
    x, beam = hx, 1
    local k = smooth((t - 1.9) / 1.9)
    if t > 1.9 then carry(prey, hx + 0.02 * sin(t * 9), mix(hy, y - 0.02, k)) end
    if t > 3.75 and not gone then gone = true; sound("ring") end
  elseif not away then
    local goal = above(MINUTE)
    beam = t > 5 and 1 or 0
    x = mix(hx, goal, smooth((t - 4) / 0.9))
    if not snapped then carry(prey, 0, 2) end    -- on board
    if t > 5.2 and t < 8 then                    -- it tugs, the hand gets longer
      if not pulls then pulls = true; sound("crumble") end
      local k = (t - 5.2) / 2.8
      stretch(MINUTE, 1 + 0.42 * k + 0.02 * sin(t * 40))
      push(MINUTE, wrap(atan(x, y) - true_angle(MINUTE)) * smooth(k * 2))
      tilt = 0.12 * sin(t * 25) * k
      y = 0.78 + 0.06 * k
    elseif t >= 8 then                           -- and has it back
      away, snapped, beam = t, true, 0
      stretch(MINUTE, 1)
      release(MINUTE, x > 0 and -16 or 16)
      release(SECOND, 7)
      shake(0, -2.5)
      burst(x, y - 0.08, 0.09, 0.6)
      loosen(prey, -x, 0.6)
      sound("spring")
    end
  else
    local u = t - away
    x, y = x + (x > 0 and 1 or -1) * 0.8 * dt, y + (0.9 - 1.2 * u) * dt
    tilt = u * 9
    if u > 2.2 then finish() end
  end
end

function draw()
  if beam > 0 then
    for i = 0, 2 do                              -- rings that run upwards in the beam
      local k = (t * 1.6 + i / 3) % 1
      ellipse(x, mix(y - 0.42, y - 0.05, k), mix(0.13, 0.05, k), mix(0.03, 0.012, k))
    end
    line(x - 0.05, y - 0.04, x - 0.14, y - 0.42)
    line(x + 0.05, y - 0.04, x + 0.14, y - 0.42)
  end
  local by = y + (away and 0 or 0.012 * sin(t * 4))
  lines(HULL, x, by, U, tilt)
  if away then lines({-9,5, -6,12, 0,14, 6,12, 9,5}, x, by, U, tilt)
  else
    ellipse(x, by + 5 * U, 9 * U, 9 * U, 0x0F)   -- the dome, and who sits in it
    circle(x, by + 8 * U, 3 * U)
    for s = -1, 1, 2 do line(x + s * U, by + 10.5 * U, x + s * 2.5 * U, by + 12.5 * U) end
    local k = floor(t * 6) % 3
    circle(x + (k - 1) * 11 * U, by, 0.009)      -- its lights
  end
end
