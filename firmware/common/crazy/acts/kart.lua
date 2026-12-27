-- One of Mario Kart's drivers races in from the left or the right and crashes into the dial
local driver = pick(8)
local left = random(0, 1) < 0.5          -- it comes from the right, looks to the left
local d = left and -1 or 1
local x, y, vx, vy, way, wheels = 0, 0, 0, 0, 0, 0
local crashed

function update(dt)
  if not crashed then
    vx = vx + 2.2 * dt
    way = way + vx * dt
    x, y = d * (-1.75 + way), -0.12
    wheels = wheels - vx * dt / 0.03
    if way < 1.75 - R - 0.14 then return end
    crashed = t
    sound("bigboom")
    shake(d * 3, 0.6)
    burst(d * -R, 0, 0.09, 0.6)
    local side = left and 3 or 9
    for i = 0, 11 do
      if i == side or i == 12 - side or random(0, 1) < 0.45 then loosen(i, d * random(0.3, 1.2), random(0, 1)) end
    end
    release(SECOND, d * 14)
    release(MINUTE, d * 5)
    release(HOUR, d * -3)
    vx, vy = -d * 0.55, 1.1
    return
  end
  vy = vy - GRAVITY * dt                  -- back, up and down out of the picture, turning
  x, y = x + vx * dt, y + vy * dt
  wheels = wheels + 9 * dt
  if t - crashed > 5 then finish() end
end

function draw()
  if y < FLOOR then return end
  local spins = crashed and floor((t - crashed) * 7) % 2 == 1
  kart(x, y, 1, left == (spins or false), driver, wheels)
  if crashed then return end
  for i = 0, 2 do                         -- its exhaust
    local u = (t * 3 + i / 3) % 1
    circle(x - d * (0.17 + 0.13 * u), y + 0.05 + 0.05 * u, 0.01 + 0.02 * u)
  end
end
