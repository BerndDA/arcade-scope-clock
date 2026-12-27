-- countdown: 3, 2, 1: the numerals jump one by one, and the 12 takes off as a rocket. It comes back by parachute
local hx, hy = home(12)
local x, y, v = hx, hy, 0
local said, lifted, open = 0, nil, nil
local smoke = {}

function update(dt)
  for i = 1, 3 do                                -- the countdown
    if t > 0.4 + 0.9 * (i - 1) and said < i then
      said = i
      loosen(4 - i, 0.1, 1.1)
      sound("check")
    end
  end
  if t < 3.1 then
    if t > 2.6 then carry(12, hx + 0.012 * sin(t * 90), hy) end
    return
  end
  if not lifted then
    lifted = t
    sound("bigboom")
    shake(0, -3)
    release(SECOND, 10)
    release(MINUTE, -4)
  end
  if not open then
    v = v + 1.1 * dt
    y = y + v * dt
    x = hx + 0.012 * sin(t * 60)
    if #smoke < 7 and t - lifted > 0.13 * #smoke then insert(smoke, {x = x, y = y - 0.12, at = t, s = random(-1, 1)}) end
    if y > 2 then open = t; y = 1.25; sound("jump") end
  else                                           -- back, swinging
    y = max(hy, y - 0.17 * dt)
    x = hx + 0.10 * sin((t - open) * 2.2) * min(1, (y - hy) * 4)
    if y <= hy then
      loosen(12, 0, 0.3)
      sound("stomp")
      finish()
    end
  end
  carry(12, x, min(y, 2))
end

function draw()
  if t > 2.4 and not open then
    local power = lifted and 1 or 0.4
    for i = -1, 1 do                             -- the flame
      line(x + i * 0.025, y - 0.07, x + i * 0.045, y - 0.07 - power * (0.10 + 0.05 * sin(t * 70 + i * 2) + (i == 0 and 0.06 or 0)))
    end
    if lifted then                               -- its nose and fins
      lines({-0.055,0.07, 0,0.16, 0.055,0.07}, x, y)
      lines({-0.06,-0.02, -0.10,-0.09, -0.05,-0.07}, x, y)
      lines({0.06,-0.02, 0.10,-0.09, 0.05,-0.07}, x, y)
    end
  end
  for _, s in ipairs(smoke) do
    local u = t - s.at
    if u < 1.3 then circle(s.x + s.s * 0.12 * u, s.y - 0.05 * u, 0.02 + 0.06 * u) end
  end
  if open then                                   -- the parachute
    local lean = 0.10 * cos((t - open) * 2.2)
    local px, py = x - lean, y + 0.22
    ellipse(px, py, 0.15, 0.10, 0x0F)
    for i = -1, 1 do
      ellipse(px + i * 0.10, py, 0.05, 0.02, 0x0F)
      line(px + i * 0.15, py, x + i * 0.03, y + 0.06)
    end
  end
end
