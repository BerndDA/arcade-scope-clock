-- cuckoo: A cuckoo lives behind the 12. It calls, eats an orb if one passes, swallows the 1, and doesn't feel well
local dx, dy = home(12)
local out, open, peck, fat = 0, 0, 0, 0
local calls, ate, sick, spat = 0, nil, nil, nil
local HEAD = {-5,-7, -8,-1, -5,6, 1,8, 6,5, 7,1, 6,-7}
local CREST = {-3,7, -7,12, -1,9, -2,14, 2,8}

function update(dt)
  -- the door: the 12 is the door
  if t < 0.6 then open = smooth(t / 0.5)
  elseif t > 9.4 then open = 1 - smooth((t - 9.6) / 0.4) end
  carry(12, dx - 0.17 * open, dy + 0.02 * open)
  out = smooth((t - 0.6) / 0.25) * (1 - smooth((t - 9.0) / 0.4))
  for i = 1, 3 do                                -- it calls
    if t > 0.9 + 0.7 * (i - 1) and calls < i then
      calls = i
      sound(i == 3 and "clear" or "ring")
      shake(0, 0.5)
    end
  end
  if t < 3.0 then out = out + 0.12 * abs(sin((t - 0.9) * PI / 0.7)) * (t > 0.9 and 1 or 0) end
  if t > 3.4 and t < 4.4 then                    -- it has seen the 1
    peck = smooth((t - 3.4) / 0.35)
    if t > 3.85 then
      if not ate then ate = t; sound("squish") end
      peck = 1 - smooth((t - 3.95) / 0.4)
    end
  end
  if ate and not spat then
    carry(1, 0, 2.2)                             -- it's inside
    fat = smooth((t - ate - 0.4) / 0.4)
    if t > 6.0 and t < 7.6 then
      if not sick then sick = true; sound("crumble") end
      fat = 1 + 0.18 * sin(t * 28)
    end
    if t >= 7.6 then                             -- and out it comes
      spat = t
      carry(1, dx + 0.30, dy + 0.02)
      loosen(1, 1.6, 1.1)
      release(SECOND, 8)
      shake(-2, 0)
      burst(dx + 0.24, dy + 0.02, 0.05, 0.5)
      sound("bigboom")
    end
  elseif spat then fat = 1 - smooth((t - spat) / 0.2) end
  if t > 10.1 then loosen(12, 0, 0.2); finish() end
end

function draw()
  if open > 0.3 then                             -- the hole
    ellipse(dx, dy, 0.085, 0.10)
  end
  if out <= 0.02 then return end
  local ox, oy = home(1)
  local bx, by = dx + 0.05, dy + 0.02 + 0.20 * out
  bx, by = mix(bx, ox - 0.10, peck), mix(by, oy + 0.05, peck)
  -- the spring it sits on
  local px, py = dx, dy
  for i = 1, 7 do
    local k = i / 7
    local qx, qy = mix(dx, bx, k) + (i < 7 and (i % 2 == 0 and 0.03 or -0.03) or 0), mix(dy, by - 0.06, k)
    line(px, py, qx, qy)
    px, py = qx, qy
  end
  local s = 0.0085 * (1 + 0.45 * fat)
  local turn = -0.5 * peck
  lines(HEAD, bx, by, s, turn)
  lines({-5,-7, 6,-7}, bx, by, s, turn)
  lines(CREST, bx, by, s, turn)
  if sick and not spat then                      -- oh dear
    line(bx + s, by + 1.5 * s, bx + 4 * s, by + 4 * s)
    line(bx + s, by + 4 * s, bx + 4 * s, by + 1.5 * s)
  else circle(bx + 2.5 * s, by + 3 * s, 1.3 * s) end
  local gape = (t > 0.9 and t < 3.0 and abs(sin((t - 0.9) * PI / 0.7)) or 0) + (peck > 0.1 and not ate and 1 or 0) + (spat and t - spat < 0.4 and 1 or 0)
  gape = min(1, gape)
  lines({6,2, 14,0, 6,-0.5}, bx, by, s, turn + 0.30 * gape)
  lines({6,-0.5, 13,-1.5, 6,-3}, bx, by, s, turn - 0.35 * gape)
end
