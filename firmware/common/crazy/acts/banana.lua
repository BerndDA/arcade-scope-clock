-- A kart drops a banana ahead of the second hand, which slips on it, three times round
local driver = pick(8)
local x, wheels = -1.6, 0
local lies                                 -- the banana's angle: four seconds ahead of the hand
local from, bx, by = {}, 0, 0
local dropped, down, slipped, dizzy

function update(dt)
  local u = slipped and t - slipped or 0
  x = -1.6 + 1.45 * t                      -- the kart, over the top
  wheels = wheels - 1.45 * dt / 0.03
  if not dropped then
    lies = true_angle(SECOND) + 0.42
    from.x, from.y = x, ground(x) + 0.05
    bx, by = sin(lies) * 0.6, cos(lies) * 0.6
    if t >= 1.1 then dropped = true end
  end
  if t >= 2 and not down then down = true; sound("ring") end
  if down and not slipped and wrap(angle(SECOND) - lies) > -0.02 then
    slipped = t
    sound("spring")
    burst(bx, by, 0.05, 0.5)
  end
  if slipped and u < 2.2 then              -- slower and slower
    set(SECOND, 3 * TAU * (1 - (1 - u / 2.2) ^ 3))
  elseif slipped and not dizzy then
    dizzy = true
    set(SECOND, 0)
    release(SECOND, 2.5)
    sound("check")
  end
  if not slipped and t >= 12 or u >= 4.5 then finish() end
end

function draw()
  if not slipped and x < 1.5 then kart(x, ground(x) + 0.01, 1, true, driver, wheels) end
  if dizzy then
    local hx, hy = tip(SECOND)
    for i = 0, 2 do
      local p = (20 + t - slipped) * 6 + i * TAU / 3
      circle(hx + 0.09 * cos(p), hy + 0.03 * sin(p), 0.011)
    end
  elseif slipped then                      -- it flies
    local u = t - slipped
    if u < 1.2 then item(bx * (1 + 1.2 * u), by * (1 + 1.2 * u) + 0.8 * u - 1.2 * u * u, 0.8276, floor(u * 9) % 2 == 1, "banana") end
  elseif dropped then
    local k = smooth((t - 1.1) / 0.9)
    item(mix(from.x, bx, k), mix(from.y, by, k) + 0.3 * k * (1 - k), 0.8276, true, "banana")
  end
end
