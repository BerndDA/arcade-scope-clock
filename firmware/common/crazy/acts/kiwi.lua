-- The Kiwi des Schicksals rolls over the top. It is heavy
local SIZE = 0.17
local x, y, turn, hit = -1.6, 0, 0, 0

function update(dt)
  local v = 0.42 + 0.25 * abs(x)
  x = x + v * dt
  turn = turn - v * dt / SIZE
  y = ground(x) + SIZE + hop(t, 0.7, 0.015)
  if abs(x) < 0.6 then lean(0, -16 * dt) end
  while hit < 3 and x > -0.33 + 0.33 * hit do   -- 11, 12, 1
    loosen((10 + hit) % 12 + 1, random(-0.2, 0.4), -0.2)
    shake(0, -1.2)
    sound("squish")
    hit = hit + 1
  end
  if x >= 1.65 then finish() end
end

function draw() kiwi(x, y, SIZE, turn) end
