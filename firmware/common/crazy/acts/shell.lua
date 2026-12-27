-- A shell bounces around inside the dial and knocks down numerals; from six on it is a strike
local x, y, vx, vy = -1.15, 0.75, 2.1, random(-1.5, -1.0)
local hits, over = 0, nil

function update(dt)
  if over then                             -- off it goes, forwards out of the picture
    vy = vy - GRAVITY * dt
    x, y = x + vx * dt * 0.6, y + vy * dt * 0.6
    if t - over >= 3 then finish() end
    return
  end
  local wx, wy, touched = vx, vy, false
  x, y = x + vx * dt, y + vy * dt
  if t > 0.45 then x, y, vx, vy, touched = bounce(x, y, vx, vy, R - 0.08) end
  if touched then
    local a = random(-0.5, 0.5)
    local c, s = cos(a), sin(a)
    vx, vy = vx * c - vy * s, vx * s + vy * c
    shake(wx * 0.5, wy * 0.5)
    sound("shield")
    release(pick(3), random(-3, 3))
  end
  hits = hits + knock(x, y, 0.15, wx, wy)
  if t + dt >= 6 or hits >= 11 then
    over = t
    burst(x, y, 0.08, 0.5)
    sound(hits >= 6 and "clear" or "explode")
  end
end

function draw()
  if y > FLOOR then item(x, y, 1, floor((over and 10 + t - over or t) * 14) % 2 == 1, "green shell") end
end
