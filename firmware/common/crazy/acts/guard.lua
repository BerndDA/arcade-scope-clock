-- CORE GUARD: the second hand is the turret and shoots the rocks that come in. For the last one it is empty
local rocks = {}
for i = 0, 5 do rocks[i] = {a = i * 2.6 + random(-0.3, 0.3), r = 1.30 + 0.10 * i} end
local clicked, over

function update(dt)
  for i = 0, 5 do
    local b, last = rocks[i], i == 5
    if not b.dead then
      b.r = b.r - 0.155 * dt * (last and 0.95 or 1)
      local due = 1.2 + 0.75 * i
      if t > due - 0.5 and t < due + 0.25 then push(SECOND, wrap(b.a - true_angle(SECOND))) end
      if not last then
        if t >= due and not b.hit then
          sound("shot")
          b.hit = due + (b.r - length(SECOND)) / 4
        end
        if b.hit and t >= b.hit then
          b.dead = true
          burst(sin(b.a) * b.r, cos(b.a) * b.r, 0.06, 0.5)
          sound("explode")
        end
      elseif t >= due and not clicked then
        clicked = true
        sound("crumble")                   -- click: empty
      elseif clicked and b.r < R + 0.06 then
        b.dead = true
        local s, c = sin(b.a), cos(b.a)
        release(SECOND, 9)
        shake(-s * 2.4, -c * 2.4)
        knock(s * 0.655, c * 0.655, 0.45, -s, -c)
        burst(s * R, c * R, 0.1, 0.6)
        sound("bigboom")
        over = t
      end
    end
  end
  if over and t - over >= 3.5 then finish() end
end

function draw()
  for i = 0, 5 do
    local b = rocks[i]
    if not b.dead then
      local s, c = sin(b.a), cos(b.a)
      rock(s * b.r, c * b.r, 0.042, t * (i % 2 == 1 and 2 or -2), -s)
      if b.hit then
        local d = b.r - (b.hit - t) * 4
        line(s * (d - 0.09), c * (d - 0.09), s * d, c * d)
      end
    end
  end
  if not over then                         -- the turret's shield turns
    local k, x, y = floor(t * 10) % 8, shaken()
    ellipse(x, y, 0.09, 0.09, 0x77 << k & 0xFF | 0x77 >> (8 - k))
  end
end
