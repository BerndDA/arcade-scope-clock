-- Mario leaps to the minute hand and pushes it back, slower and slower, until the clock has had enough
local x, y, vx, vy, right = 0, 0, 0, 0, true
local flies, holds

-- where he holds it: behind its tip, to push it back in time
local function hold()
  local a, l = angle(MINUTE), length(MINUTE) * 0.92
  local px, py = -cos(a), sin(a)
  return sin(a) * l - px * 0.075, cos(a) * l - py * 0.10 - 0.10, px > 0
end

function update(dt)
  if not flies then
    local hx, hy, r = hold()
    local k = clamp(t / 1.1, 0, 1)
    local from = hx < 0 and -1.5 or 1.5
    x = from + (hx - from) * k
    y = hy * k - 0.4 * (1 - k) + 2.2 * k * (1 - k)
    if k < 1 then right = from < 0 else right = r end
    if t >= 1.1 and not holds then holds = true; sound("crumble") end
    if t > 1.1 then push(MINUTE, -0.75 * smooth((t - 1.1) / 2.6) + 0.025 * sin(t * 31)) end
  end
  if t >= 3.9 and not flies then
    flies = true
    local a = angle(MINUTE)
    sound("spring")
    release(MINUTE, 11)
    release(SECOND, 6)
    shake(0.8, 0.8)
    burst(x, y + 0.12, 0.06, 0.5)
    vx, vy = cos(a) * 1.9, -sin(a) * 1.2 + 1.3
  end
  if flies then
    vy = vy - GRAVITY * dt
    x, y = x + vx * dt, y + vy * dt
  end
  if t >= 7 then finish() end
end

function draw()
  if y < FLOOR then return end
  if flies then mario(x, y, 1, floor(t * 8) % 2 == 1, "dead")
  elseif t < 1.1 then mario(x, y, 1, right, t < 0.6 and "leap" or "fall")
  else mario(x, y, 1, right, "run" .. 1 + floor(t * 12) % 3) end
  if holds and not flies and t > 1.6 then  -- it's hard work
    for i = 0, 1 do
      local u, s = (t * 1.7 + 0.5 * i) % 1, i == 1 and 1 or -1
      ellipse(x + s * (0.06 + 0.07 * u), y + 0.24 + 0.05 * u - 0.16 * u * u, 0.006, 0.011)
    end
  end
end
