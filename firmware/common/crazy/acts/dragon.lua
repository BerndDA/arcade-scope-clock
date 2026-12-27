-- Bubble Bobble's dragon blows three bubbles; each floats off with a numeral and bursts
local STAND = 0.30
local x, y = 1.5, 0
local bubbles, blown = {}, {false, false, false}

function update(dt)
  if t < 2 then x = 1.5 - (1.5 - STAND) * t / 2
  elseif t > 5.6 then x = STAND + (t - 5.6) * 0.65
  else x = STAND end
  y = ground(x) + ((t < 2 or t > 5.6) and hop(t, 0.5, 0.06) or 0)
  for i = 1, 3 do
    local since = t - 2.3 - 0.9 * (i - 1)
    if since >= 0 and not blown[i] then
      blown[i] = true
      local n = pick(12) - 1
      for k = 1, 12 do                     -- one that is there, and nobody else's
        local _, _, how = numeral(n)
        if how == "home" and not (bubbles[1] and bubbles[1].n == n) and not (bubbles[2] and bubbles[2].n == n) then break end
        n = (n + 5) % 12
      end
      bubbles[i] = {x = x - 0.14, y = y + 0.12, n = n, on = true}
      sound("ring")
    end
    local b = bubbles[i]
    if b and b.on then
      if since < 1.2 then                  -- to its numeral
        local hx, hy = home(b.n)
        local k = min(1, 4 * dt)
        b.x, b.y = b.x + (hx - b.x) * k, b.y + (hy - b.y) * k
      else                                 -- and away with it
        local _, _, how = numeral(b.n)
        if how == "home" then how = "held" end
        b.y = b.y + 0.22 * dt
        b.x = b.x + (0.12 * sin(since * 3) - 0.25 * b.x) * dt
        if how == "held" then carry(b.n, b.x, b.y) end
        if since > 3.3 or b.y > 0.92 then
          b.on = false
          sound("stomp")
          burst(b.x, b.y, 0.05, 0.35)
          if how == "held" then loosen(b.n, 0, 0.1) end
        end
      end
    end
  end
  if t >= 8.2 then finish() end
end

function draw()
  local stands = t > 2 and t < 5.6
  if x < 1.45 then dragon(x, y, 1, t > 5.6, stands and 0 or t * 10, stands and t < 4.7 and (t > 2.1 and (t - 2.1) % 0.9 or 0) < 0.45) end
  local sx, sy = shaken()
  for i = 1, 3 do
    local b = bubbles[i]
    if b and b.on then
      local w, r = 0.006 * sin(t * 7 + i - 1), min(0.095, 0.03 + 0.1 * (t - 2.3 - 0.9 * (i - 1)))
      ellipse(b.x + sx, b.y + sy, r + w, r - w)
      ellipse(b.x + sx, b.y + sy, 0.7 * r, 0.7 * r, 2)
    end
  end
end
