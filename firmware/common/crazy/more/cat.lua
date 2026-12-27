-- cat: A cat sits on the clock. It looks at you, and pushes a numeral off the edge. Very slowly. Then another one
local x, y, walk = -1.5, 0, 0
local SEAT = 0.02
local BODY = {-10,0, -13,6, -11,14, -5,19, 1,20, 5,19, 9,13, 10,0, -10,0}
local HEAD = {-7,0, -8,7, -7,14, -3,10, 3,10, 7,14, 8,7, 7,0, 3,-3, -3,-3, -7,0}
local LEGS = {{-8,0, -6,-6}, {-3,0, -4,-6}, {4,0, 6,-6}, {8,0, 7,-6}}
local U = 0.0092
local victims, at_, pushed = {1, 2}, {2.6, 6.0}, {0, 0}
local fell, leaves = {}, 9.6
local look, paw = 0, nil

function update(dt)
  if t < 2 then x = -1.5 + (SEAT + 1.5) * t / 2; walk = t * 14
  elseif t > leaves then x = SEAT + (t - leaves) * 0.8; walk = t * 14
  else x = SEAT; walk = nil end
  y = ground(x)
  paw = nil
  look = 0
  for i = 1, 2 do
    local since = t - at_[i]
    if since > 0 and not fell[i] then
      local hx, hy = home(victims[i])
      -- a push, a look at you, a push, a look at you, and the last push
      local k = since < 0.5 and 0 or since < 0.9 and (since - 0.5) * 0.5 or since < 1.6 and 0.2
             or since < 2.0 and 0.2 + (since - 1.6) * 0.5 or since < 2.6 and 0.4 or 0.4 + (since - 2.6) * 2
      if since < 0.9 or since > 1.6 and since < 2.0 or since > 2.6 then look = 1 end
      hx = hx + 0.14 * k
      paw = {hx - 0.05, hy + 0.05}
      carry(victims[i], hx, hy)
      if k > 1 then
        fell[i] = t
        loosen(victims[i], 0.35, 0.1)
        sound("crumble")
      end
    elseif fell[i] and t - fell[i] < 1.1 then look = 2 end      -- where did it go?
  end
  if t > leaves + 2 then finish() end
end

function draw()
  local fx = walk and 1 or 1
  if walk then                                   -- on its way, from the side
    local by = y + 0.075 + 0.008 * abs(sin(walk))
    lines({-14,0, -13,8, 10,8, 11,0, -14,0}, x, by, U)
    for i = 1, 4 do
      local s = sin(walk + i * 1.7) * 3
      line(x + LEGS[i][1] * U * 1.3, by, x + (LEGS[i][1] * 1.3 + s) * U, y)
    end
    lines(HEAD, x + 15 * U, by + 9 * U, U * 0.8)
    circle(x + 17 * U, by + 13 * U, 0.008)
    lines({-14,7, -19,12, -20,20, -17,25}, x, by, U, 0.12 * sin(t * 6))
    return
  end
  lines(BODY, x, y, U)
  local hx, hy = x + (look > 0 and 3 or 0) * U, y + 22 * U - (look == 2 and 3 * U or 0)
  lines(HEAD, hx, hy, U, look == 2 and -0.25 or 0)
  local ex = look > 0 and 2 * U or 0
  local blinks = t % 2.3 < 0.12
  for s = -1, 1, 2 do                            -- eyes, whiskers
    if blinks then line(hx + s * 4 * U - 0.012, hy + 5 * U, hx + s * 4 * U + 0.012, hy + 5 * U)
    else ellipse(hx + s * 3.6 * U + ex, hy + (look == 2 and 3 or 5) * U, 0.009, 0.016) end
    line(hx + s * 4 * U, hy + U, hx + s * 12 * U, hy + 2 * U)
  end
  lines({-1.5,1, 1.5,1, 0,-0.5, -1.5,1}, hx, hy + U, U)
  -- the tail hangs over the dial and swings like a pendulum
  local a = 0.45 * sin(t * PI)
  local tx, ty = x - 9 * U, y + 2 * U
  local mx, my = tx - 0.05 + 0.08 * sin(a), ty - 0.10
  line(tx, ty, mx, my)
  line(mx, my, mx + 0.16 * sin(a), my - 0.13)
  if paw then
    line(x + 7 * U, y + 9 * U, paw[1], paw[2])
    line(x + 9 * U, y + 6 * U, paw[1], paw[2] - 0.025)
    circle(paw[1], paw[2] - 0.012, 0.018)
  end
end
