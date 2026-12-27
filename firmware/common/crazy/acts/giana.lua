-- Giana hops over the dial, jumps on the 12 and stomps: the top falls off
local x, y = -1.5, 0
local stomped

function update(dt)
  if t < 2.2 then x = -1.5 + 1.4 * t / 2.2
  elseif t < 3 then x = -0.1 + 0.1 * (t - 2.2) / 0.8
  elseif t > 5.4 then x = (t - 5.4) * 0.75 end
  y = ground(x)
  if t < 2.2 or t > 5.4 then y = y + hop(t, 0.55, abs(x) > 0.6 and 0.12 or 0.05)
  elseif t < 3 then y = y + hop(t - 2.2, 0.8, 0.24)
  else y = y + hop(t - 3, 0.4, 0.03) end
  if t >= 2.2 and not jumped then jumped = true; sound("jump") end
  if t >= 3 and not stomped then
    stomped = true
    sound("stomp")
    shake(0, -2.6)
    ring(0, R, 0.05, 0.7)
    loosen(12, random(-0.2, 0.2), 0)
    loosen(11, -0.5, 0.2)
    loosen(1, 0.5, 0.2)
    release(SECOND, 5)
    release(MINUTE, -2.5)
  end
  if t >= 7.6 then finish() end
end

function draw()
  local rocks = t > 3 and t < 5.4
  local run = (t < 2.2 or t > 5.4) and t * 16 or 0
  if rocks then giana(x, y, 1, floor(t * 2.5) % 2 == 1, run, 0, 0.9 + 0.7 * sin(t * 15.7), 1 + 0.06 * sin(t * 20))
  else giana(x, y, 1, true, run, 0, 0.4 * sin(t * 16), 0) end
end
