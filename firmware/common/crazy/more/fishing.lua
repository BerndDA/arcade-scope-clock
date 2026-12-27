-- fishing: Giana goes fishing from the top of the clock. An old boot, a 6, and then something very big
local SEAT = -0.24
local x, y = -1.5, 0
local bait, rod, stage, since = nil, 0, 1, 0
local hx, hy = 0, 0                              -- the hook
local flies, vx, vy
local BOOT = {-4,8, 2,8, 2,0, 8,-1, 9,-6, -5,-6, -4,8}
local jerk = 0

local function rod_tip() return x + 0.24, y + 0.30 - 0.10 * jerk end

function update(dt)
  since = since + dt
  jerk = 0
  if flies then
    vy = vy - GRAVITY * dt
    x, y = x + vx * dt, y + vy * dt
    if t - flies > 2.4 then finish() end
    return
  end
  if stage == 1 then                             -- here she comes
    x = min(SEAT, -1.5 + 0.85 * t)
    y = ground(x) + (x < SEAT and hop(t, 0.5, 0.06) or 0)
    if x >= SEAT and t > 2 then stage, since = 2, 0; sound("jump") end
    return
  end
  local tx, ty = rod_tip()
  local sx, sy = home(6)
  local down = sy + 0.10
  hx = tx + 0.02 * sin(t * 3)
  if stage == 2 or stage == 4 or stage == 6 then -- the hook goes down
    hy = mix(ty, stage == 6 and 0.15 or down, smooth(since / 1.1))
    if since > 1.5 then
      stage, since = stage + 1, 0
      sound(stage == 7 and "crumble" or "ring")
    end
  elseif stage == 3 or stage == 5 then           -- a bite
    jerk = since < 0.4 and abs(sin(since * 24)) or 0.4
    hy = mix(down, ty - 0.10, smooth((since - 0.4) / 1.1))
    if stage == 5 then carry(6, hx, hy - 0.08) end
    if since > 1.9 then
      if stage == 5 then loosen(6, 0.9, 0.5) end  -- too small: she throws it back
      stage, since = stage + 1, 0
      sound("jump")
    end
  else                                           -- the hour hand is on it, and it is strong
    local k = min(1, since / 2.2)
    local a = wrap(atan(hx, hy) - true_angle(HOUR))
    push(HOUR, a * smooth(since / 0.8))
    local px, py = tip(HOUR)
    hx, hy = px, py
    jerk = 0.8 + 0.4 * sin(t * 30)
    x = SEAT + 0.10 * k * abs(sin(t * 9))
    y = ground(x)
    if since > 2.4 then
      flies = t
      vx, vy = 0.7, 1.7
      release(HOUR, a > 0 and -14 or 14)
      release(MINUTE, 5)
      release(SECOND, 9)
      shake(1.5, -2)
      burst(hx, hy, 0.08, 0.6)
      sound("spring")
    end
  end
end

function draw()
  if flies then
    if y > FLOOR then giana(x, y, 1, floor(t * 9) % 2 == 1, t * 20, 0, 1.2, 0) end
    return
  end
  giana(x, y, 1, true, stage == 1 and t * 14 or 0, 0, stage == 1 and 0 or 0.9 + 0.3 * jerk, 0)
  if stage == 1 then return end
  local tx, ty = rod_tip()
  line(x + 0.05, y + 0.12, x + 0.16, y + 0.26 - 0.03 * jerk)       -- the rod, it bends
  line(x + 0.16, y + 0.26 - 0.03 * jerk, tx, ty)
  line(tx, ty, hx, hy)
  ellipse(hx + 0.012, hy, 0.014, 0.018, 0xE1)
  if stage == 3 then lines(BOOT, hx, hy - 0.07, 0.009, 0.2 * sin(t * 5)) end
  if stage == 4 and since < 0.7 then lines(BOOT, hx + 1.4 * since, hy + 0.3 * since - 2 * since * since, 0.009, since * 9) end
end
