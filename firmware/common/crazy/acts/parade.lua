-- Each full hour: Giana, Mario, the dragon and a kart over the dial, with fireworks
local driver = pick(8)
local x, shots = -1.5, 0

function update(dt)
  x = -1.5 + 0.42 * t
  if t > 0.8 + 0.9 * shots and shots < 9 then
    local a = random(-2.4, 2.4)
    shots = shots + 1
    if shots % 2 == 1 then burst(sin(a) * 0.45, cos(a) * 0.45, 0.08, 0.8) else ring(sin(a) * 0.45, cos(a) * 0.45, 0.08, 0.8) end
    sound("ring")
  end
  if t >= 11.8 then finish() end
end

function draw()
  for i = 0, 3 do
    local px = x - 0.48 * i
    local y = ground(px)
    if px > -1.4 and px < 1.4 then
      if i == 0 then giana(px, y + hop(t, 0.5, 0.04), 1, true, t * 11, 0, 0.9 + 0.5 * sin(t * 12), 0)
      elseif i == 1 then mario(px, y, 1, true, "walk" .. 1 + floor(t * 7) % 3)
      elseif i == 2 then dragon(px, y, 1, true, t * 8)
      else kart(px, y + 0.01, 1, true, driver, -t * 14) end
    end
  end
end
